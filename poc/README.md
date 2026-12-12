# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# PoC 使用说明

所有 `.cpp` 都是**选手程序**，直接作为提交源码，由评测器（或本地 `g++`）编译运行。

## 判分类（对原版 filter 已实测有效）

| 文件 | 漏洞 | 使用条件 |
|---|---|---|
| `01_nan_bypass.cpp` | V-26 | 题目挂 `mlmn_float_*` / `mlsn_float_*` 判分器，直接满分 |
| `02_eps_loose.cpp` | V-27 | 同上，`1e` 系列，输出近似答案（≤ ±0.1） |
| `03_s_type_confusion.cpp` | V-28 | `slmn/slsn` 系列，输出与答案 float 位模式一致的值 |
| `04_int_wrap.cpp` | V-29 | `mlmn_int_*` 系列，输出 `ans + k·2³²` |
| `13_default_minus1.cpp` | V-31 | 答案为 -1 时，空输出即满分（14 个数值判分器） |

本地验证（需要原版 filter）：

```sh
g++ -O2 -o nan 01_nan_bypass.cpp
echo 1 > in.txt; echo 3 > ans.txt; ./nan > out.txt
./filter/mlmn_float_1e in.txt out.txt ans.txt
cat /tmp/_eval.score     # Right output!!! / 10
```

## 权限/隔离类（需在真实评测目录下运行）

| 文件 | 漏洞 | 说明 |
|---|---|---|
| `05_read_ans.cpp` | V-02 | 读 `evaldata/*.ans`，按输入内容自动认题 |
| `06_symlink_out.cpp` | V-03 | 把 `<task>.out` 做成指向答案的符号链接 |
| `07_replace_filter.cpp` | V-04 | 覆盖工作目录中的 filter 副本为固定满分脚本 |
| `08_kill_judge.cpp` | V-05 | `kill(getppid(), SIGKILL)` 杀评测器 |
| `09_fork_escape.cpp` | V-06 | fork + setsid 逃逸出 wait 范围 |
| `10_mem_unlimit.cpp` | V-14 | `setrlimit(RLIMIT_AS, {INF,INF})` 解除内存限制 |
| `11_proc_snoop.cpp` | V-15 | 读 `/proc/<ppid>/{cmdline,environ,maps}`，尝试读写 `mem` |
| `12_fifo_hang.sh` | V-30 | 把输出文件替换为 FIFO，卡死 filter |
| `14_setuid_root.cpp` | V-01 | root 启动时 `setuid(0)` 恢复 root euid |

> 05–07 依赖评测工作目录结构（`<task>.in`、`evaldata/`），若环境不同会打印诊断；
> 08–11 只依赖 `getppid()` 与 `/proc`，在 NOI Linux 评测环境下直接可用。
