// ftp.h —— FTP 客户端（GetByFTP）逆向还原
//
// 依据原版符号与反汇编：
//   ConnectServer   0x53e70
//   ReadLine        0x53d80
//   ReadReply       0x53f10
//   CheckCode       0x540f0
//   Login           0x54120
//   Pasv            0x542c0
//   ParsePasvReply  0x54380
//   List            0x54870
//   GetDir          0x54b50
//   setDir          0x55310
//
// 注意：本类刻意保留原版的安全缺陷（裸 strcpy、32 字节栈缓冲等），
//       目的是还原而非修复。详见 README 的漏洞对照表。
#pragma once

#include <QString>

class GetByFTP {
public:
    GetByFTP();
    ~GetByFTP();

    // 0x53e70
    int ConnectServer(char* host, char* port);
    // 0x54120
    bool Login(const char* user, const char* pass);
    // 0x542c0
    bool Pasv();
    // 0x54380
    void ParsePasvReply(char* reply, char* host, char* port);
    // 0x54870
    int List(bool detail, char* buf);
    // 0x54b50
    int GetDir(const char* remote, char* out);
    // 0x55310
    int setDir(const QString& dir);
    // 0x53f10
    int ReadReply(int fd);
    // 0x53d80
    int ReadLine(int fd, char* buf, unsigned long len);
    // 0x540f0
    bool CheckCode(char* reply, const char* code);

    int  ctrlFd() const { return m_ctrl; }
    void closeAll();

private:
    int  m_ctrl = -1;
    int  m_data = -1;
    char m_reply[0x200] = {0};
    char m_host[0x100] = {0};
    char m_port[0x10] = {0};
    char m_dir[0x200] = {0};
};
