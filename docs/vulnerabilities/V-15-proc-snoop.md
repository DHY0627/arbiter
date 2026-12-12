# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-15 /proc 无隔离，选手可读写评测器内存

> 等级：🔴 高危 ｜ 类别：权限与隔离 ｜ 位置：系统配置（`/proc/<ppid>/`）+ V-01 ｜ 证据：A+B

## 1. 漏洞摘要

降权失败使选手与评测器同 uid，`/proc` 未挂 `hidepid`，选手程序可读取评测器的 `cmdline`/`environ`/`maps`，并通过 `/proc/<ppid>/mem` 读写评测器内存——包括分数变量。

## 2. 触发原理

由于 V-01，选手进程与评测器同 uid；Linux 默认 `/proc/<pid>` 对同 uid 用户可读（`cmdline`、`environ`、`maps`、`fd` 等），`/proc/<pid>/mem` 在同 uid 且未设置 dumpable=0 时也可写。

攻击者可以：

- `cat /proc/<ppid>/environ`：读取环境变量（可能含 FTP 口令、路径）；
- `cat /proc/<ppid>/cmdline`：确认评测器身份与参数；
- `/proc/<ppid>/maps` + `/proc/<ppid>/mem`：定位评测器内存中的分数变量、任务结构体，直接改写分数或路径；
- 结合 `ptrace`（同 uid 时通常允许）进行完整进程注入。

## 3. 触发过程

1. 选手程序 `getppid()` 得到评测器 pid。
2. 读取 `/proc/<ppid>/environ`、`cmdline`、`maps` 收集信息。
3. `open("/proc/<ppid>/mem", O_RDWR)`，根据 maps 定位 `score` 全局变量或结构体字段。
4. `pwrite` 改写分数为 10（或改写任务路径/限制值）。
5. 评测器汇总时读到被篡改的分数。

## 4. 影响

分数可被任意篡改；评测器进程的完整控制面（环境、内存、fd）暴露给选手程序。

## 5. PoC

- `poc/11_proc_snoop.cpp`：读取父进程 `cmdline`/`environ`/`maps`，并尝试以 `O_RDWR` 打开 `/proc/<ppid>/mem`。
  运行前提：同 uid（V-01）+ 默认 `/proc` 挂载。

## 6. 修复建议

1. 真正降权到不同 uid 后，`/proc/<pid>/` 默认不可跨 uid 访问。
2. 挂载 `/proc` 时加 `hidepid=2`（需要容器/init 层面）。
3. 评测器自身设置 `prctl(PR_SET_DUMPABLE, 0)` 防止同 uid 的 ptrace/mem 访问。

## 7. 参考

- 环境验证：本机 `/proc` 默认挂载可复现

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
