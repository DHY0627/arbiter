# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# 项目总览：样本、执行链与审计方法

## 1. 背景

Arbiter（`arbiter_local`）是 CCF / NOI 系列竞赛使用的**单机版评测客户端**：题库以题包形式分发，选手在离线机器上用 GUI 选择题目、编译自己的程序、用本地数据自测。它自带一套判分器（`filter/` 目录下的独立 ELF），负责把选手输出与标准答案逐点比较并打分。

它的威胁模型是「使用者只评自己的题、自己的代码」。本审计正是针对这个假设：**一旦选手程序本身是不可信的**（比赛机器可能被选手控制、或题包来源不可信），这套系统能否守住判分正确性与系统边界？

结论是不能。详细漏洞见 [vulnerabilities/](vulnerabilities/)，本文只给出样本、执行链与方法学。

## 2. 样本信息

| 项目 | 内容 |
|---|---|
| 文件名 | `arbiter_local` |
| 类型 | ELF64 x86-64 **PIE**，动态链接，Qt5 GUI |
| 大小 / 入口 | 1,065,888 B / 0x18bc0 |
| BuildID | `cd86a5760d699faf0dd2c59ff7387118f8339c3a` |
| 符号 | **未 strip**（携带 `.symtab`，481 个全局函数），函数名直接可读 |
| 编译器 | GCC 9.3.0 (Ubuntu 9.3.0-17ubuntu1~20.04) |
| 加固 | PIE + Full RELRO + NX；`_FORTIFY_SOURCE`（`__sprintf_chk`/`__strcpy_chk`）+ 栈保护 |
| 判分器 | `filter/` 下 30 个约 17 KB 的独立 ELF，每个测试点/题型一份 |

判分器独立于主程序，可单独执行，这是本审计能做**原版二进制实测**（B 层证据）的基础。

## 3. 执行链

GUI 只负责配置，真正评测逻辑集中在 `TaskTest` / `sampletest` / `runUnderCtrl` / `callfilter` / `readscorefile`：

```
TaskTest (0x75850)
 ├─ 0x75a95 sprintf("cp -f %s/%s/%s %s")
 │   0x75a9f system()                  // 评测开始前，把 filter 复制到工作目录（仅一次）
 ├─ for i in 0..samplenum-1: sampletest(i) (0x751d0)
 │   ├─ 0x7542b sprintf / 0x75433 system  → cp -f <题包输入> ./<task>.in
 │   ├─ 0x754b6 sprintf / 0x754e4 system  → chmod 444 ./<task>.in
 │   ├─ 0x7550c sprintf("%s/%s/%s%d.ans") // 构造标准答案路径
 │   ├─ 0x7551e access(ans, F_OK)          // 答案不存在 → "cannot find %s" + exit(1)
 │   ├─ 0x7555d runUnderCtrl("./task", tl, ml, ...)  (0x74a20)
 │   │     [父] alarm/signal 计时，fork (0x74a7a)
 │   │     [子] 0x74cff setrlimit(RLIMIT_AS, {mem<<20, RLIM_INFINITY})
 │   │          0x74bb1 seteuid(60000) → 0x74bbb setuid(60000)
 │   │          0x74bc5 setgid(2000)   → 0x74bcf setegid(2000)
 │   │          0x74bde execl("./task", "./task", NULL)
 │   │     [父] 0x74b3c wait4；超时 0x74b11 kill
 │   ├─ 0x7559c unlink("/tmp/_eval.score")  // 删除旧分数文件
 │   ├─ 0x755c1 sprintf("./%s %s.in %s.out %s")
 │   │  0x755cb callfilter (0x75140)
 │   │     open("/tmp/_eval.score", O_RDWR|O_CREAT|O_TRUNC, 0600)  // flags=0x242
 │   │     dup2(score_fd, 1) → system(cmd) → 恢复 stdout
 │   └─ 0x755dd readscorefile("/tmp/_eval.score", &score) (0x74fd0)
 │         getdelim 读第一行（消息）→ fscanf("%d") 读分数 → strcpy 回写
 └─ 汇总 fprintf
```

要点：

- **filter 在评测开始时被复制到工作目录**，之后以 `./<plug> ...` 形式被 `system()` 调用——选手程序运行期可覆盖它（V-04）。
- **选手输出文件 `./<task>.out` 在 `runUnderCtrl` 之后不会被删除**，filter 直接 `fopen(out,"r")` 读取——符号链接攻击成立（V-03）。
- **降权发生在 fork 出的子进程内**，且四步调用不检查返回值（V-01）。

### 关键常量（`.rodata`）

| 常量 | 地址 | 用途 |
|---|---|---|
| `%s/evaldata/%s%d.ans` | 0x99d84 | 标准答案路径 |
| `%s/%s/%s%d.in` | 0x99da0 | 输入文件路径 |
| `cp -f %s ./%s.in` | 0x99db4 | 拷贝输入 |
| `chmod 444 ./%s.in` | 0x99dc3 | 输入只读 |
| `./%s %s.in %s.out %s` | 0x99df9 | **filter 调用命令** |
| `cp -f %s/%s/%s %s` | 0x99e0f | **拷贝 filter** |
| `rm -rf %s;rm -rf %s.o` | 0x99e55 | 清理命令（分号拼接！） |
| `/tmp/_eval.score` | 0x99d66 | 固定分数文件 |
| `chmod +x ./%s` | 0x99d79 | filter 可执行化 |
| `%d %d %.3f %s\n` | 0x99e22 | `setAllTask` 的 sscanf 格式 |
| `/proc/%d/stat` | 0x99cf8 | 进程状态读取 |

### 关键函数地址

`main` 0x17b50 · `CompileSrc` 0x74f60 · `GenCompCmd` 0x74f40/0x74600 · `runUnderCtrl` 0x74a20 · `TaskTest` 0x75850 · `sampletest` 0x751d0 · `callfilter` 0x75140 · `readscorefile` 0x74fd0 · `set_ticker` 0x74750 · `ParsePasvReply` 0x54380 · FTP `Login` 0x54120 · `adddir` 0x93910 · `MyStat` 0x98ba0

## 4. 审计方法

### 4.1 证据分级

| 等级 | 定义 | 产物 |
|---|---|---|
| **A** | `objdump -d` 得到的指令级事实，地址可复核 | `evidence/disasm_*.txt` |
| **B** | 原版 ELF（未修改）直接运行的行为实测 | `evidence/filter_matrix.txt`、`evidence/v31_default_minus1.txt` |
| **C** | 还原工程 / 第三方审计材料的演示 | 不采用，仅作旁证（见 [third-party-comparison.md](third-party-comparison.md)） |

判分类结论（V-26/27/28/29/30/31）一律以 **B 层**为准：直接运行 `filter/` 下的原版判分器，喂构造好的输入/输出/答案，读取 `/tmp/_eval.score` 的结果。这样能避免「还原代码与真实二进制不一致」造成的误判。

### 4.2 复现环境

本仓库不包含 Arbiter 官方二进制（`arbiter_local` 与 `filter/`），复现时请从官方发行包提取。审计主机为 aarch64（Orange Pi 5 Plus），工具链：

| 工具 | 位置 | 用途 |
|---|---|---|
| `x86_64-linux-gnu-objdump`（binutils 2.44） | `/tmp/tools/usr/bin/` | 反汇编 x86-64 目标 |
| `qemu-x86_64`（qemu-user 10.0.13） | `/tmp/tools/usr/bin/` | 在 aarch64 上运行 x86-64 ELF |
| amd64 libc6 2.44 sysroot | `/tmp/amd64-sysroot/` | qemu 的动态链接库 |

x86-64 主机上无需 qemu，直接执行即可。aarch64 主机需要：

```sh
# 1) 准备 amd64 sysroot（libc6 amd64 deb 解包到 /tmp/amd64-sysroot）
# 2) qemu 的动态链接器路径修正
mkdir -p /tmp/amd64-sysroot/lib64
ln -sf ../usr/lib64/ld-linux-x86-64.so.2 /tmp/amd64-sysroot/lib64/ld-linux-x86-64.so.2

# 3) 运行判分器（参数：输入文件 输出文件 答案文件）
qemu-x86_64 -L /tmp/amd64-sysroot filter/mlmn_float_1e in.txt out.txt ans.txt
cat /tmp/_eval.score
```

判分器输出约定：`/tmp/_eval.score` 第一行是消息（`Right output!!!` / `Player's output file not found` / `Player's number differs...` 等），第二行是分数（0 或 10）。

### 4.3 判分器命名规则

`filter/` 下 30 个判分器按 `<类型><模式>_<格式>_<精度>` 命名：

| 前缀 | 含义 |
|---|---|
| `mlmn` / `mlsn` | 第一输出是数值；`m` = 多行/多值模式，`l` = 行，`m`/`s` 位区分「宽松（eps）比较」与「严格（位模式）比较」 |
| `slmn` / `slsn` | 第一输出是字符串 |
| `fulltext_e` | 全文精确比较 |
| `mlss_*` / `slss_*` | 忽略行首尾空格 / 不忽略空格 |
| `network_e` | 网络题判分 |
| 后缀 `_1e`…`_5e` | 精度等级（1 位小数到 5 位小数） |

## 5. 漏洞分类速览

| 类别 | 编号 | 核心问题 |
|---|---|---|
| 权限与隔离 | V-01 V-02 V-05 V-06 V-15 V-16 V-20 | 降权失败、答案可读、无进程/文件系统隔离 |
| 文件系统与竞态 | V-03 V-04 V-07 V-11 V-17 V-18 V-24 | 符号链接跟随、filter 可替换、固定路径竞态 |
| 判分器逻辑 | V-26 V-27 V-28 V-29 V-30 V-31 | NaN、eps 过宽、位模式比较、整数截断、FIFO、默认值 -1 |
| 内存安全与注入 | V-08 V-08b V-09 V-10 V-12 V-19 V-23 V-25 | `strcpy`/`sscanf`/`system()` 拼接 |
| 网络与工程 | V-13 V-14 V-21 V-22 | 明文口令、rlimit 可解除、编译无限制、CRLF |
| 评测流程（补充） | V-32 V-33 V-34 | 路径长度溢出 abort、玩家名注入 `system()`、清理命令作用于可配置目录 |

修复建议汇总见 [remediation.md](remediation.md)。
