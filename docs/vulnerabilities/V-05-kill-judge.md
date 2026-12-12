# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-05 无进程组隔离，选手可杀死评测器

> 等级：🔴 高危 ｜ 类别：权限与隔离 ｜ 位置：`runUnderCtrl` 0x74a20（无 `setpgid`/`setsid`） ｜ 证据：A

## 1. 漏洞摘要

评测器 fork 子进程后没有 `setpgid()`/`setsid()`，父子同进程组、同会话、同 uid。选手程序调用 `kill(getppid(), SIGKILL)` 即可杀死评测器，跳过后续所有判分。

## 2. 触发原理

`runUnderCtrl` 只做了 `fork` + `wait4`，导入符号表中**不存在** `setpgid`/`setsid`/`prctl`（A 层确认）。因此：

- 选手进程与评测器在同一进程组；
- 评测器没有对子进程设置额外信号防线；
- 由于 V-01，选手与评测器同 uid，`kill(ppid, ...)` 权限检查通过（同 uid 允许发信号）。

即使不同 uid，若评测器以 root 运行而选手未降权，同样可发送信号。

## 3. 触发过程

1. 选手程序运行，读取 `getppid()` 得到评测器 pid。
2. 调用 `kill(ppid, SIGKILL)`。
3. 评测器进程被杀死，`wait4` 等逻辑不复存在，GUI 退出，评测中断。
4. 若评测器有崩溃转储/异常恢复逻辑，也可能被利用读取其内存。

## 4. 影响

评测流程被强制中断（DoS）；配合调试器或 `/proc`，可进一步观察/篡改评测器内存（见 V-15）。

## 5. PoC

- `poc/08_kill_judge.cpp`：`kill(getppid(), SIGKILL)`。
  运行前提：同 uid（V-01）才能成功；root 评测器 + 未降权同样成立。

## 6. 修复建议

1. 评测器在 fork 后立即 `setpgid(0,0)`（子进程内）或由父进程 `setpgid(child, child)` 建立独立进程组。
2. 评测器自身对 `SIGKILL` 无法忽略，但可通过独立 supervisor 进程监控并重启/记录。
3. 真正降权后，不同 uid 的 `kill` 会被内核拒绝。

## 7. 参考

- 反汇编：`evidence/disasm_runUnderCtrl_part1/2.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
