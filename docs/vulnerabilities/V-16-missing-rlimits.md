# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-16 资源限制几乎全缺（只有 RLIMIT_AS）

> 等级：🔴 高危 ｜ 类别：权限与隔离 ｜ 位置：0x74cff / 0x74d39 ｜ 证据：A

## 1. 漏洞摘要

全程序 `setrlimit` 只出现两处，均为 RLIMIT_AS，没有 RLIMIT_CPU/FSIZE/NPROC/NOFILE/STACK/CORE 限制；也没有 cgroup、seccomp。选手可耗尽 CPU、写满磁盘、fork 炸弹、产生 core dump。

## 2. 触发原理

A 层确认：

- 全程序 `setrlimit` 只有 0x74cff 与 0x74d39 两处，都作用于 `RLIMIT_AS`（内存）。
- 导入符号中没有 `setrlimit` 对其它资源的调用，也没有 `prctl`/`seccomp`/`setpgid`/`setsid`/`chroot`/`unshare`/`setgroups`。

后果：

- **CPU**：无 `RLIMIT_CPU`，选手可无限占用 CPU（评测器靠 alarm/超时 kill 只是部分缓解），多进程时更严重；
- **磁盘**：无 `RLIMIT_FSIZE`，选手可写满 `/tmp` 或磁盘；
- **进程数**：无 `RLIMIT_NPROC`，可 fork 炸弹；
- **文件描述符**：无 `RLIMIT_NOFILE`，可耗尽 fd；
- **core dump**：无 `RLIMIT_CORE`，崩溃时可能向磁盘写 core（若系统启用）；
- **栈**：无 `RLIMIT_STACK` 上限控制（默认 8M）。

## 3. 触发过程

1. 选手程序 fork 大量子进程（或写超大文件、无限循环）。
2. 评测器只限制内存，CPU/磁盘/fd/进程数不受约束。
3. 评测机资源被耗尽，其他评测/评委操作受影响。
4. 若产生 core dump，崩溃时的进程内存（含选手数据）被写入磁盘。

## 4. 影响

评测机 DoS；资源耗尽影响所有评测；core dump 可能泄露信息。

## 5. PoC

- 部分覆盖：`poc/10_mem_unlimit.cpp`（内存）、`poc/09_fork_escape.cpp`（进程逃逸）。
- CPU/磁盘/fd 类 PoC 需要额外编写（环境相关）。

## 6. 修复建议

1. 在 supervisor 中设置完整资源集：`RLIMIT_CPU`、`RLIMIT_FSIZE`、`RLIMIT_NPROC`、`RLIMIT_NOFILE`、`RLIMIT_CORE=0`、`RLIMIT_STACK`。
2. 使用 cgroup v2（`cpu.max`、`memory.max`、`pids.max`、`io.max`）。
3. 使用 seccomp-bpf 限制可用系统调用（禁止 clone 创建进程、socket 等）。

## 7. 参考

- 反汇编：`evidence/disasm_runUnderCtrl_part1.txt`、`part2.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
