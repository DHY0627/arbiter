// arbiter.cpp - Arbiter Local 评测核心的逆向还原实现
// 目标: 功能等价地复现 arbiter_local 的评测流程（不含 Qt GUI）
//
// 说明:
//   1) 保留了原程序的命令拼接方式（sprintf + system），以便与二进制行为一致；
//      这些正是原程序的安全弱点，见 README 的“漏洞对照”一节。
//   2) 保留了原程序的降权顺序与 rlimit 设置（包括其缺陷），未做“修正”，
//      因为本项目的目的是还原，而不是修复。
//
// 编译: make

#include "core.h"

#include <cerrno>
#include <cmath>
#include <csignal>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <fcntl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <sys/types.h>

// ---------------------------------------------------------------------------
// 全局状态（对应 .bss 中的 _ZL14userprogrampid / _ZL4ruse / _ZL10exitstatus）
// ---------------------------------------------------------------------------
static pid_t userprogrampid = 0;

// 原程序 .bss 中的 _ZL10exitstatus（callfilter 返回值，仅记录不判断）
static int g_exitstatus = 0;

static volatile sig_atomic_t g_alarm = 0;

static void sig_alarm(int) { g_alarm = 1; }
void sig_child(int) { /* 原程序: 空实现，仅用于打断 wait */ }

// ---------------------------------------------------------------------------
// GenCompCmd  (0x74600)
// 模板形如 "gcc -o %o %i "，把 %i / %o 替换为 %s 后填充 src / exe。
// ---------------------------------------------------------------------------
int GenCompCmd(char* out, const char* src, const char* exe,
               const char* tmpl, size_t outsz)
{
    char fmt[256];

    // strcpy(fmt, tmpl) —— 原程序 0x7465f（_chk 版本上限 256）
    if (strlen(tmpl) >= sizeof(fmt)) return 0;
    strcpy(fmt, tmpl);

    // 把 %i / %o 占位符统一改成 %s（原程序 0x7467c / 0x74697）
    for (char* p = fmt; *p; ++p) {
        if (p[0] == '%' && (p[1] == 'i' || p[1] == 'o')) p[1] = 's';
    }

    // sprintf(out, fmt, exe, src) —— 对应 "gcc -o %o %i"
    snprintf(out, outsz, fmt, exe, src);
    return 1;
}

// ---------------------------------------------------------------------------
// CompileSrc  (0x74f60)
// 执行编译命令，然后检查产物是否存在（fopen "rb"）。
// ---------------------------------------------------------------------------
int CompileSrc(char* src, char* cmd)
{
    sync();
    fflush(nullptr);

    system(cmd);                 // 原程序 0x74f80

    sync();
    fflush(nullptr);

    FILE* f = fopen(src, "rb");  // 原程序 0x74f9b，格式串 "rb"
    if (f) {
        fclose(f);
        return CORE_COMPILE_OK;
    }
    return CORE_COMPILE_FAIL;
}

// ---------------------------------------------------------------------------
// runUnderCtrl  (0x74a20)
//   prog      可执行文件路径
//   timelimit 秒
//   memlimit  MB（<=0 表示不限制）
//   used      返回 CPU 时间（秒）
//   status    返回状态字符串
//   exitcode  返回子进程退出码
// ---------------------------------------------------------------------------
int runUnderCtrl(char* prog, float timelimit, int memlimit,
                 float* used, char* status, int* exitcode)
{
    sync();

    // signal(SIGCHLD, sig_child) —— 0x74a57
    struct sigaction sa{};
    sa.sa_handler = sig_child;
    sa.sa_flags = SA_RESTART;
    sigaction(SIGCHLD, &sa, nullptr);

    pid_t pid = fork();          // 0x74a7a
    userprogrampid = pid;

    if (pid < 0) {
        // 0x74daf: "Client of evaluate system error."
        strcpy(status, "Client of evaluate system error.");
        if (used) *used = 0;
        if (exitcode) *exitcode = 0;
        return CORE_SYSERR;
    }

    if (pid == 0) {
        // ---------------- 子进程 ----------------
        alarm(0);
        close(0);
        int fd0 = open("/dev/null", O_RDONLY);   // 0x74b79
        (void)fd0;
        close(1);
        int fd1 = open("/dev/null", O_WRONLY);   // 0x74b9e
        (void)fd1;

        // 内存限制: RLIMIT_AS = memlimit MB
        // 注意: rlim_max 被设为 RLIM_INFINITY（原程序 0x74ccd），
        //       这意味着子进程可自行把软限制提回无限。
        if (memlimit > 0) {
            struct rlimit old{};
            if (getrlimit(RLIMIT_AS, &old) == 0) {
                struct rlimit nr{};
                nr.rlim_cur = static_cast<rlim_t>(memlimit) << 20;
                nr.rlim_max = RLIM_INFINITY;
                if (setrlimit(RLIMIT_AS, &nr) != 0) {
                    nr.rlim_cur = nr.rlim_max = old.rlim_cur;
                    setrlimit(RLIMIT_AS, &nr);
                }
            }
        }

        // 降权（原程序顺序: seteuid -> setuid -> setgid -> setegid，均不检查返回值）
        seteuid(60000);
        setuid(60000);
        setgid(2000);
        setegid(2000);

        execl(prog, prog, static_cast<char*>(nullptr));   // 0x74bde
        perror("#####execl error");                        // 0x74f88
        _exit(-1);
    }

    // ---------------- 父进程 ----------------
    struct sigaction sa2{};
    sa2.sa_handler = sig_alarm;
    sa2.sa_flags = 0;            // 不设 SA_RESTART，让 wait4 被 EINTR 打断
    sigaction(SIGALRM, &sa2, nullptr);

    g_alarm = 0;
    alarm(static_cast<unsigned>(std::ceil(timelimit > 0 ? timelimit : 0.0f)));

    int st = 0;
    struct rusage ru{};
    for (;;) {
        pid_t r = wait4(pid, &st, 0, &ru);
        if (r == pid) break;

        if (r < 0 && errno == EINTR) {
            if (g_alarm) {
                // 超时: kill(SIGKILL) + 回收
                kill(pid, SIGKILL);
                wait4(pid, &st, 0, &ru);
                alarm(0);
                if (used) {
                    *used = static_cast<float>(ru.ru_utime.tv_sec + ru.ru_stime.tv_sec) +
                            static_cast<float>(ru.ru_utime.tv_usec + ru.ru_stime.tv_usec) / 1e6f;
                }
                strcpy(status, "Time out.");      // 0x9a0a0 区
                if (exitcode) *exitcode = 0;
                return CORE_TIMEOUT;
            }
            continue;
        }
        // 其他错误
        alarm(0);
        strcpy(status, "Client of evaluate system error.");
        if (used) *used = 0;
        if (exitcode) *exitcode = 0;
        return CORE_SYSERR;
    }

    alarm(0);

    float t = static_cast<float>(ru.ru_utime.tv_sec + ru.ru_stime.tv_sec) +
              static_cast<float>(ru.ru_utime.tv_usec + ru.ru_stime.tv_usec) / 1e6f;
    if (used) *used = t;
    if (exitcode) *exitcode = WIFEXITED(st) ? WEXITSTATUS(st) : -1;

    // 时间超限（以 rusage 统计为准）
    if (t > timelimit) {
        strcpy(status, "Time out.");
        return CORE_TIMEOUT;
    }

    // 段错误视为内存超限（原程序 0x74e53 检查 WTERMSIG == SIGSEGV）
    if (WIFSIGNALED(st) && WTERMSIG(st) == SIGSEGV) {
        strcpy(status, "Exceeding memory limit.");
        return CORE_MLE;
    }

    status[0] = '\0';
    return CORE_OK;
}

// ---------------------------------------------------------------------------
// callfilter  (0x75140)
// 把 stdout 重定向到 /tmp/_eval.score 后执行 filter 命令。
// ---------------------------------------------------------------------------
int callfilter(char* cmd)
{
    sync();

    int saved = dup(1);                       // 0x75156
    int fd = open("/tmp/_eval.score",
                  O_RDWR | O_CREAT | O_TRUNC, 0600);   // 0x75160
    if (fd < 0) {
        close(saved);
        return -1;
    }
    close(1);
    dup2(fd, 1);
    close(fd);

    int rc = system(cmd);                     // 0x7519c

    dup2(saved, 1);
    close(saved);
    return rc;
}

// ---------------------------------------------------------------------------
// readscorefile  (0x74fd0)
// 从分数文件读取第一个整数。
// ---------------------------------------------------------------------------
int readscorefile(char* path, int* score)
{
    // 原程序 0x74fd0：getdelim 读第一行（判分消息）→ fscanf("%d") 读分数
    //              → strcpy(path, line) 把消息拷回调用者缓冲（V-18 溢出点）
    char* line = nullptr;
    size_t cap = 0;
    int s = 100;

    FILE* f = fopen(path, "r");
    if (!f) return -1;

    if (getline(&line, &cap, f) < 0) {
        fclose(f);
        free(line);
        return -1;
    }
    for (char* p = line; *p; ++p)
        if (*p == '\n') *p = 0;

    if (fscanf(f, "%d", &s) != 1) {
        fclose(f);
        free(line);
        return -1;
    }
    fclose(f);

    *score = s;
    strcpy(path, line);   // 原程序行为：无长度检查
    free(line);
    return 0;
}

// ---------------------------------------------------------------------------
// sampletest  (0x751d0)
// 单个测试点: 拷输入 -> 运行 -> 调 filter -> 读分
// ---------------------------------------------------------------------------
int sampletest(CTaskInfoC* t, int idx, int* score, float* used, char* status)
{
    char home[1024] = {0};
    char task[1024] = {0};
    char plug[1024] = {0};
    char cmd[4096]  = {0};

    // 原程序用 strcpy_chk(dst, src, 0x400) 拷贝三个字段
    snprintf(home, sizeof(home), "%s", t->home.c_str());
    snprintf(task, sizeof(task), "%s", t->taskname.c_str());
    snprintf(plug, sizeof(plug), "%s", t->plugname.c_str());

    // 1) 拷贝输入文件到当前目录: "cp -f %s/%s/%s%d.in ./%s.in"
    snprintf(cmd, sizeof(cmd), "cp -f %s/%s/%s%d.in ./%s.in",
             home, "evaldata", task, idx, task);
    system(cmd);

    // 2) 加只读权限: "chmod 444 ./%s.in"
    snprintf(cmd, sizeof(cmd), "chmod 444 ./%s.in", task);
    system(cmd);

    // 3) 运行选手程序（原程序传入的是 "./<task>" 形式的路径）
    char prog[1024];
    snprintf(prog, sizeof(prog), "./%s", task);

    int exitcode = 0;
    int rc = runUnderCtrl(prog, t->timelimit, t->memlimit, used, status, &exitcode);

    // 4) 运行异常直接返回
    if (rc != CORE_OK) {
        *score = 0;
        return rc;
    }

    // 5) 调用 filter: "./%s %s.in %s.out %s/evaldata/%s%d.ans"
    snprintf(cmd, sizeof(cmd), "./%s %s.in %s.out %s/%s/%s%d.ans",
             plug, task, task, home, "evaldata", task, idx);

    // 6) 调用 filter（原始实现不检查返回值，只记录到全局 g_exitstatus）
    g_exitstatus = callfilter(cmd);

    // 7) 读取分数（原程序传栈缓冲，readscorefile 会 strcpy 回写）
    char scorepath[512];
    snprintf(scorepath, sizeof(scorepath), "%s", "/tmp/_eval.score");
    if (readscorefile(scorepath, score) < 0) {
        *score = 0;
        return CORE_SYSERR;
    }
    return CORE_OK;
}

// ---------------------------------------------------------------------------
// TaskTest  (0x75850)
// 拷贝 filter 到当前目录，逐样例评测，输出每点结果。
// ---------------------------------------------------------------------------
int TaskTest(CTaskInfoC* t, FILE* log, int* total)
{
    char cmd[4096] = {0};

    // 原程序: "cp -f %s/%s/%s %s"
    snprintf(cmd, sizeof(cmd), "cp -f %s/%s/%s ./%s",
             t->home.c_str(), t->taskname.c_str(), t->plugname.c_str(),
             t->plugname.c_str());
    system(cmd);

    int sum = 0;
    for (int i = 1; i <= t->samplenum; ++i) {
        int   sc = 0;
        float used = 0.0f;
        char  st[128] = {0};

        sampletest(t, i, &sc, &used, st);

        // 原程序格式: "%d %d %.3f %s\n"
        if (log) fprintf(log, "%d %d %.3f %s\n", i, sc, used, st);
        sum += sc;
    }

    if (total) *total = sum;
    return sum;
}
