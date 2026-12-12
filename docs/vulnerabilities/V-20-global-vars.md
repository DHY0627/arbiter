# V-20 全局变量跨线程共享（userprogrampid / ruse / exitstatus）

> 等级：🟡 低危 ｜ 类别：工程 ｜ 位置：`.bss` ｜ 证据：A

## 1. 漏洞摘要

多个评测状态（选手进程 pid、资源使用、退出状态）存放在全局变量中，GUI 线程与评测线程并发读写，存在数据竞争；一个评测的状态可能被另一个评测覆盖。

## 2. 触发原理

A 层可见 `userprogrampid`、`ruse`、`exitstatus` 等符号位于 `.bss`，被 `runUnderCtrl`/`wait4` 路径读写。Qt GUI 事件循环与评测线程并发访问这些全局变量，没有互斥保护：

- 两个题目同时评测时，`userprogrampid` 可能被覆盖，导致 `kill`/`wait4` 操作错误进程；
- `ruse`/`exitstatus` 的读写无锁，统计结果可能错乱。

这是工程质量问题，不一定构成直接可利用漏洞，但会放大 V-05/V-06（进程管理）的影响。

## 3. 触发过程

1. 同时触发两个评测（GUI 操作或脚本）。
2. 两个线程同时执行 `runUnderCtrl`，全局 pid/状态被交叉写入。
3. 评测器可能 kill 错进程、统计错乱。

## 4. 影响

并发评测时结果不稳定/进程管理错误，属于可靠性问题。

## 5. PoC

- 无 PoC。

## 6. 修复建议

1. 状态改为评测任务结构体（每个 TaskTest 一份），避免全局。
2. 必须共享时加互斥锁。

## 7. 参考

- 符号：`userprogrampid`、`ruse`、`exitstatus`（`.bss`）

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
