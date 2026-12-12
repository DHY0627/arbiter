# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-06 孙进程逃逸（只 wait 直接子进程）

> 等级：🟠 中危 ｜ 类别：权限与隔离 ｜ 位置：`runUnderCtrl` 0x74b3c `wait4` ｜ 证据：A

## 1. 漏洞摘要

评测器只 `wait4` 直接子进程。选手程序 fork 出孙进程后让父进程立即退出，孙进程被 init 收养并继续运行，不受评测器控制。

## 2. 触发原理

`runUnderCtrl` 的父进程对 fork 出的直接子进程调用 `wait4`（0x74b3c），子进程再 fork 的孙进程不会被回收。Linux 中父进程退出后孙进程被 init（或 subreaper）收养，继续存活。

由于评测器没有 `setsid`/进程组 kill（V-05），也不会遍历清理孙进程，孙进程可以在评测结束后长期运行。

## 3. 触发过程

1. 选手程序 `fork()`。
2. 父进程（直接子进程）立即 `return 0`，评测器认为该样例结束。
3. 子进程 `setsid()` 脱离会话，被 init 收养。
4. 孙进程继续运行：可循环写入 `/tmp/_eval.score`（影响后续判分）、持续消耗 CPU/内存、或等待下次评测再次触发。

## 4. 影响

评测结束后仍有未授权进程驻留，可污染后续评测的分数文件、资源统计或环境状态；也可作为持久化驻留。

## 5. PoC

- `poc/09_fork_escape.cpp`：fork + `setsid`，孙进程 `pause()` 长期存活（注释中给出改为循环写 score 的提示）。

## 6. 修复建议

1. 使用 `PIDEVENT`/`subreaper`（`prctl(PR_SET_CHILD_SUBREAPER)`）或 `cgroup` 追踪并回收全部后代进程。
2. 评测结束时遍历 `/proc` 中同 uid 的进程或按进程组 `kill(-pgid, SIGKILL)`。
3. 与 V-05 的独立进程组方案配合。

## 7. 参考

- 反汇编：`evidence/disasm_runUnderCtrl_part2.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
