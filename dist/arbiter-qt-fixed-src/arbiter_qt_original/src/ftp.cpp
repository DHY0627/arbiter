// ftp.cpp —— FTP 客户端实现（还原原版行为，含原有缺陷）
#include "ftp.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

GetByFTP::GetByFTP() = default;

GetByFTP::~GetByFTP() { closeAll(); }

void GetByFTP::closeAll()
{
    if (m_ctrl >= 0) { ::close(m_ctrl); m_ctrl = -1; }
    if (m_data >= 0) { ::close(m_data); m_data = -1; }
}

// 0x53e70
int GetByFTP::ConnectServer(char* host, char* port)
{
    struct addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo* res = nullptr;
    if (getaddrinfo(host, port, &hints, &res) != 0 || !res)
        return -1;
    int fd = ::socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd < 0) { freeaddrinfo(res); return -1; }
    if (::connect(fd, res->ai_addr, res->ai_addrlen) != 0) {
        freeaddrinfo(res); ::close(fd); return -1;
    }
    freeaddrinfo(res);
    m_ctrl = fd;
    return 0;
}

// 0x53d80
int GetByFTP::ReadLine(int fd, char* buf, unsigned long len)
{
    if (len == 0) return -1;
    unsigned long i = 0;
    while (i + 1 < len) {
        char c;
        ssize_t n = ::recv(fd, &c, 1, 0);
        if (n <= 0) break;
        buf[i++] = c;
        if (c == '\n') break;
    }
    buf[i] = 0;
    return (int)i;
}

// 0x53f10
int GetByFTP::ReadReply(int fd)
{
    char buf[0xc8] = {0};
    int r = ReadLine(fd, buf, sizeof(buf));
    if (r <= 0) return -1;
    // 原版行为：无长度检查地拷入成员
    strcpy(m_reply, buf);
    return 0;
}

// 0x540f0
bool GetByFTP::CheckCode(char* reply, const char* code)
{
    if (!reply || !code) return false;
    return strncmp(reply, code, strlen(code)) == 0;
}

// 0x54120
bool GetByFTP::Login(const char* user, const char* pass)
{
    char cmd[0x200];
    snprintf(cmd, sizeof(cmd), "USER %s\r\n", user);
    ::send(m_ctrl, cmd, strlen(cmd), 0);
    ReadReply(m_ctrl);

    snprintf(cmd, sizeof(cmd), "PASS %s\r\n", pass);   // 明文密码
    ::send(m_ctrl, cmd, strlen(cmd), 0);
    ReadReply(m_ctrl);
    return CheckCode(m_reply, "230");
}

// 0x542c0
bool GetByFTP::Pasv()
{
    const char* cmd = "PASV\r\n";
    ::send(m_ctrl, cmd, strlen(cmd), 0);
    ReadReply(m_ctrl);
    if (!CheckCode(m_reply, "227"))
        return false;
    ParsePasvReply(m_reply, m_host, m_port);
    return true;
}

// 0x54380 —— 原版缺陷：
//   1) host 目标缓冲仅 32 字节（调用方 List 的栈上），strcpy 无长度检查
//   2) strchr 返回 NULL 时直接解引用写入
void GetByFTP::ParsePasvReply(char* reply, char* host, char* port)
{
    if (reply[0] != '2' || reply[1] != '2' || reply[2] != '7')
        return;

    char* p = strchr(reply, '(');
    if (!p) p = reply;
    else ++p;

    char* start = p;
    for (int i = 0; i < 4; ++i) {
        char* q = strchr(start, ',');
        if (!q) break;          // 原版未判空即写入（此处保留 break 以免自崩溃，见 README）
        *q = '.';
    }
    // 找第 4 个逗号处截断
    char* q = start;
    for (int i = 0; i < 4 && q; ++i) q = strchr(q, ',');
    if (q) *q = 0;

    strcpy(host, start);        // 无长度检查：溢出点

    // 端口：最后两个逗号分隔的数字
    char* last = strrchr(reply, ')');
    if (last) *last = 0;
    char* c1 = strrchr(reply, ',');
    if (c1) {
        char* c2 = nullptr;
        for (char* t = reply; t < c1; ++t) if (*t == ',') c2 = t;
        if (c2) {
            int hi = atoi(c2 + 1);
            int lo = atoi(c1 + 1);
            snprintf(port, 0x10, "%d", hi * 256 + lo);
        }
    }
}

// 0x54870
int GetByFTP::List(bool detail, char* buf)
{
    char host[32];              // 原版栈缓冲仅 32 字节
    char port[16];
    if (!Pasv())
        return -1;
    ParsePasvReply(m_reply, host, port);

    m_data = -1;
    struct sockaddr_in sa{};
    sa.sin_family = AF_INET;
    sa.sin_port = htons((uint16_t)atoi(port));
    sa.sin_addr.s_addr = inet_addr(host);
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    if (::connect(fd, (struct sockaddr*)&sa, sizeof(sa)) != 0) {
        ::close(fd); return -1;
    }
    m_data = fd;

    const char* cmd = detail ? "LIST\r\n" : "NLST\r\n";
    ::send(m_ctrl, cmd, strlen(cmd), 0);
    ReadReply(m_ctrl);

    if (buf) {
        memset(buf, 0, 0x200);
        char tmp[0x400] = {0};
        ssize_t n = ::recv(fd, tmp, sizeof(tmp) - 1, 0);
        if (n > 0) {
            tmp[n] = 0;
            strcpy(buf, tmp);   // 目标 512 字节，无长度检查
        }
    }
    ::close(fd);
    m_data = -1;
    return 0;
}

// 0x54b50
int GetByFTP::GetDir(const char* remote, char* out)
{
    char cmd[0x200];
    snprintf(cmd, sizeof(cmd), "CWD %s\r\n", remote);   // 无过滤，可 CRLF 注入
    ::send(m_ctrl, cmd, strlen(cmd), 0);
    ReadReply(m_ctrl);
    if (!CheckCode(m_reply, "250"))
        return -1;

    snprintf(cmd, sizeof(cmd), "PWD\r\n");
    ::send(m_ctrl, cmd, strlen(cmd), 0);
    ReadReply(m_ctrl);
    if (out) {
        char* q1 = strchr(m_reply, '"');
        char* q2 = q1 ? strchr(q1 + 1, '"') : nullptr;
        if (q1 && q2) {
            size_t n = (size_t)(q2 - q1 - 1);
            memcpy(out, q1 + 1, n);
            out[n] = 0;
        }
    }
    return 0;
}

// 0x55310
int GetByFTP::setDir(const QString& dir)
{
    const QByteArray b = dir.toLatin1();
    strcpy(m_dir, b.constData());   // 成员缓冲 512 字节，无长度检查
    char cmd[0x200];
    snprintf(cmd, sizeof(cmd), "CWD %s\r\n", m_dir);
    ::send(m_ctrl, cmd, strlen(cmd), 0);
    ReadReply(m_ctrl);
    return CheckCode(m_reply, "250") ? 0 : -1;
}
