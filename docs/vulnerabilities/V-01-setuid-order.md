# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-01 降权顺序错误且不检查返回值

> 等级：🔴 高危 ｜ 类别：权限与隔离 ｜ 位置：`runUnderCtrl` 0x74bb1–0x74bcf ｜ 证据：A

## 0. 部署前提

实际部署中，评测器 `arbiter_local` **以普通用户身份运行，而不是 root**（官方 NOI Linux 的启动方式）。
本漏洞因此有两种形态，危害不同：

| 评测器启动身份 | 降权结果 | 实际危害 |
|---|---|---|
| 普通用户（实际部署） | 四个调用全部 `EPERM`，选手与评测器同 uid/gid/组 | 同用户越权：选手可读写评测器可访问的一切（答案、其他选手文件、题库），可 `kill` 评测器、扫 `/proc/<ppid>` |
| root（仅当评测机被 root 启动/安装） | `ruid=0, euid=60000`，选手 `setuid(0)` 即恢复 root | 完整 root 提权 |

两种形态都需要修复。本仓库的源码修复采用部署自适应：`euid==0` 时才切换
uid/gid，普通用户运行时不尝试切换（避免把评测整体打成 126）。部署方仍应把
评测器本身跑在专用低权限用户下，以缩小同 uid 越权的范围。

## 1. 漏洞摘要

评测前依次调用 seteuid / setuid / setgid / setegid，顺序错误（先放弃 uid 特权再设置 gid），且四步返回值全部丢弃。结果是降权失败：选手进程与评测器同 uid（实际部署即同用户越权）；root 启动时选手还能恢复 root。

## 2. 触发原理

`runUnderCtrl`（0x74a20）在 `execl` 选手程序前的降权序列（A 层，objdump）：

```
74bb1: call seteuid@plt   ; seteuid(60000)
74bbb: call setuid@plt    ; setuid(60000)
74bc5: call setgid@plt    ; setgid(2000)
74bcf: call setegid@plt   ; setegid(2000)
74bde: call execl@plt
```

四次调用之间**没有任何 `test` 或条件跳转**，返回值全部丢弃。`execl` 之前也没有任何 `setgroups()` / `initgroups()` 调用（导入符号表中不存在）。

按 Linux `setuid(2)` 语义：

- **非 root 启动（NOI Linux 常态）**：进程没有 `CAP_SETUID` / `CAP_SETGID`，`seteuid(60000)`、`setuid(60000)`、`setgid(2000)`、`setegid(2000)` 全部返回 `EPERM`。选手进程保持评测器原来的 uid/gid —— 与评测器同 uid、同组、同 `/proc`、同可写工作目录。
- **root 启动**：`seteuid(60000)` 成功（euid 变成 60000，capabilities 被清空）；随后 `setuid(60000)` 因无 `CAP_SETUID` 且 60000 ≠ ruid/suid（均为 0）而 `EPERM`；`setgid(2000)` / `setegid(2000)` 同样 `EPERM`。最终进程状态为 **ruid=0、suid=0、euid=60000** —— 选手程序调用一次 `setuid(0)` 即可把 euid 恢复为 0，**直接拿到 root**。

正确的写法应当先 `setgroups()`、再 `setgid()`、最后 `setuid()`，每步检查返回值并在失败时 `_exit()`。

## 3. 触发过程

1. 用任意权限启动 Arbiter（普通用户或 root 都可以）并加载一道题。
2. 点击评测，评测器进入 `sampletest` → `runUnderCtrl`，fork 子进程。
3. 子进程执行上述四步降权：普通用户场景全部失败且无人检查；root 场景 euid 变为 60000 但 ruid/suid 仍为 0。
4. 子进程 `execl` 选手程序，选手程序继承错误的安全上下文。
5. 在选手程序里调用 `getuid()` / `geteuid()` / `getgid()` / `getegid()` 即可观察到（普通用户：四个值与评测器相同；root：`getuid()==0`）。
6. root 场景下再调用 `setuid(0)`，`geteuid()` 恢复为 0，即可读写任意 root 文件。

## 4. 影响

这是其余所有权限类漏洞（V-02、V-03、V-04、V-05、V-06、V-15）的总开关：一旦选手程序没有真正降权，读答案、换 filter、杀评测器、翻 `/proc/<ppid>/mem` 全部成立。

实际部署（评测机普通用户运行）下，危害收敛为**同 uid 越权**而非 root 提权，
但题目答案、评分结果、其他选手数据通常都在评测器用户可读范围内，影响仍然严重。

## 5. PoC

- `poc/14_setuid_root.cpp`：root 启动场景下调用 `setuid(0)` 恢复 root euid，并尝试打开 `/etc/shadow` 验证。
- 普通用户场景：任意选手程序打印 `getuid()/geteuid()` 即可，无需单独 PoC。

## 6. 修复建议

1. 顺序改为 `setgroups(0, NULL)` → `setgid(2000)` → `setuid(60000)`，每步检查返回值，任一失败立即 `_exit(EXIT_FAILURE)`，绝不继续 exec。
2. root 场景应使用 `setresuid(60000,60000,60000)` / `setresgid(2000,2000,2000)` 一次性设置三个 ID，避免中间态。
3. 更稳妥的方案是特权 supervisor + 非特权 worker 进程分离，worker 启动参数与句柄由 supervisor 在降权后传递。
4. 部署自适应：评测机以普通用户运行时应跳过切换（无 `CAP_SETUID`，强行切换只会失败），
   但部署方必须让评测器本身以专用低权限用户运行，否则选手与评测器同用户，隔离无从谈起。

## 7. 参考

- 反汇编：`evidence/disasm_runUnderCtrl_part1.txt`、`evidence/disasm_runUnderCtrl_part2.txt`
- 相关：`setrlimit` 序列（V-14/V-16）也在同一函数内

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
