# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# Arbiter Local 安全审计

对 **CCF / NOI 单机版评测系统 Arbiter**（`arbiter_local`）的静态逆向与二进制实测安全审计。

> 审计对象：`arbiter_local`（ELF64 x86-64 PIE，BuildID `cd86a5760d699faf0dd2c59ff7387118f8339c3a`，1,065,888 B，未 strip）
> 配套组件：`filter/` 下 30 个独立判分器 ELF
> 审计方式：静态反汇编（A 层）+ 原版 ELF 行为实测（B 层），**不使用**任何还原代码的推断
> 日期：2026-12-12

---

## 一、一句话结论

选手程序只需输出 `printf("nan")`，即可在 **10 个浮点判分器**上全部判对；标准答案恰为 `-1` 时，**空输出**即可在 14 个数值判分器上满分；降权链实现有缺陷，选手进程与评测器**同一 uid**（实际部署中评测机以普通用户运行，此时为同 uid 越权；仅当评测机被 root 启动时，选手还能通过 `setuid(0)` 恢复 root）。

---

## 二、信任模型为什么失效

Arbiter Local 的信任模型是「使用者只评自己的题、自己的代码」。审计发现该模型在四个层面全部失效：

| 层面 | 结论 | 代表漏洞 |
|---|---|---|
| **判分正确性** | 浮点判分器存在 NaN 绕过、eps=0.1、s 类位模式比较、整数截断、默认值 -1 碰撞 | V-26 / V-27 / V-28 / V-29 / V-31 |
| **权限隔离** | 降权顺序错误且不检查返回值，选手与评测器同 uid；无 chroot / namespace / seccomp | V-01 / V-05 / V-06 / V-16 |
| **文件系统** | 标准答案同 uid 可读；输出符号链接被跟随；filter 可被替换；分数文件固定路径可竞态 | V-02 / V-03 / V-04 / V-07 |
| **内存安全** | FTP 解析 `strcpy` 栈溢出、无宽度 `%s`、无界拷贝；命令模板未转义导致 `system()` 注入 | V-08 / V-09 / V-11 / V-12 / V-19 / V-25 |

---

## 三、漏洞总览（35 条）

> 等级：🔴 高危 / 🟠 中危 / 🟡 低危；证据：A = 反汇编，B = 原版 ELF 实测。
> 点击编号进入单条漏洞详情（触发原理 / 触发过程 / PoC / 修复）。

### 权限与隔离

| 编号 | 漏洞 | 位置 | 等级 | 证据 |
|---|---|---|---|---|
| [V-01](docs/vulnerabilities/V-01-setuid-order.md) | 降权顺序错误且不检查返回值 | `runUnderCtrl` 0x74bb1–0x74bcf | 🔴 | A |
| [V-02](docs/vulnerabilities/V-02-read-answer.md) | 标准答案同 uid 可读 | `evaldata/*.ans` | 🔴 | A+B |
| [V-05](docs/vulnerabilities/V-05-kill-judge.md) | 无进程组隔离，可杀评测器 | `runUnderCtrl` 无 `setpgid` | 🔴 | A |
| [V-06](docs/vulnerabilities/V-06-fork-escape.md) | 孙进程逃逸（只 wait 直接子进程） | `runUnderCtrl` 0x74b3c `wait4` | 🟠 | A |
| [V-15](docs/vulnerabilities/V-15-proc-snoop.md) | `/proc/<ppid>` 可读写评测器 | 系统配置 | 🔴 | A+B |
| [V-16](docs/vulnerabilities/V-16-missing-rlimits.md) | 资源限制几乎全缺 | 0x74cff / 0x74d39 | 🔴 | A |
| [V-20](docs/vulnerabilities/V-20-global-vars.md) | 全局变量跨线程共享 | `.bss` | 🟡 | A |

### 文件系统与竞态

| 编号 | 漏洞 | 位置 | 等级 | 证据 |
|---|---|---|---|---|
| [V-03](docs/vulnerabilities/V-03-symlink-out.md) | 输出文件符号链接被跟随 | filter `fopen(out,"r")` | 🔴 | A+B |
| [V-04](docs/vulnerabilities/V-04-replace-filter.md) | filter 可被选手替换 | `TaskTest` 0x75a95 / `callfilter` 0x7519c | 🔴 | A |
| [V-07](docs/vulnerabilities/V-07-score-race.md) | 分数文件竞态 | `callfilter` 0x75171 | 🟠 | A |
| [V-11](docs/vulnerabilities/V-11-readscorefile-strcpy.md) | `readscorefile` 裸 `strcpy` | 0x75098 | 🟠 | A |
| [V-17](docs/vulnerabilities/V-17-truncate-arbitrary.md) | 任意文件截断 | `open(O_TRUNC)` 0x75171 | 🟠 | A |
| [V-18](docs/vulnerabilities/V-18-readscorefile-unbounded.md) | `readscorefile` 无界拷贝 | 0x7503c→0x75098 | 🟠 | A |
| [V-24](docs/vulnerabilities/V-24-compile-residue.md) | 编译产物残留 | — | 🟡 | A |

### 判分器逻辑

| 编号 | 漏洞 | 位置 | 等级 | 证据 |
|---|---|---|---|---|
| [V-26](docs/vulnerabilities/V-26-nan-bypass.md) | **NaN 绕过浮点判分** | filter `comisd`+`jbe` | 🔴 | B |
| [V-27](docs/vulnerabilities/V-27-eps-loose.md) | eps 容差 0.1 | filter 0x2140 | 🟠 | B |
| [V-28](docs/vulnerabilities/V-28-type-confusion.md) | s 类类型混淆（位模式比较） | `slmn_*` 0x1480 | 🟠 | B |
| [V-29](docs/vulnerabilities/V-29-int-truncation.md) | 整数截断等价（ans + 2³²） | `mlmn_int_*` | 🟡 | B |
| [V-30](docs/vulnerabilities/V-30-fifo-hang.md) | 输出文件类型未校验（FIFO 阻塞） | filter `fopen` | 🟠 | B |
| [V-31](docs/vulnerabilities/V-31-default-minus1.md) | **默认值 -1 碰撞** | 数值判分器变量初值 | 🟠 | B |

### 内存安全与命令注入

| 编号 | 漏洞 | 位置 | 等级 | 证据 |
|---|---|---|---|---|
| [V-08](docs/vulnerabilities/V-08-ftp-stack-overflow.md) | `ParsePasvReply` 栈溢出 | 0x54408 | 🔴 | A |
| [V-08b](docs/vulnerabilities/V-08b-ftp-null-deref.md) | `ParsePasvReply` 空指针写 | 0x543ea | 🟡 | A |
| [V-09](docs/vulnerabilities/V-09-setalltask-sscanf.md) | `setAllTask` 无宽度 `%s` | 0x5fd17 | 🟠 | A |
| [V-10](docs/vulnerabilities/V-10-ftp-list-strcpy.md) | FTP `List` 512B 缓冲 + `strcpy` | 0x549be | 🟠 | A |
| [V-12](docs/vulnerabilities/V-12-rm-rf-injection.md) | `rm -rf %s;rm -rf %s.o` 注入 | 0x99e55 | 🟠 | A |
| [V-19](docs/vulnerabilities/V-19-gcc-injection.md) | 编译模板注入 | `GenCompCmd` 0x7464f | 🟠 | A |
| [V-23](docs/vulnerabilities/V-23-filename-space.md) | 文件名空格错位 | 全部 `system()` 模板 | 🟡 | A |
| [V-25](docs/vulnerabilities/V-25-adddir-injection.md) | `adddir` 命令注入 | 0x93910 | 🟠 | A |

### 评测流程（V-32–V-34，2026-12-13 补充）

| 编号 | 漏洞 | 位置 | 等级 | 证据 |
|---|---|---|---|---|
| [V-32](docs/vulnerabilities/V-32-evalplayer-path-overflow.md) | 评测路径无长度校验，超长路径 abort | `evalPlayer` 0x645fd/0x653fb/0x65399 | 🟠 | A |
| [V-33](docs/vulnerabilities/V-33-playername-command-injection.md) | 玩家名未过滤拼入 `system()`（需名单被污染） | `evalPlayer` 0x654af（`cp -rf %s/%s/* ./`） | 🟠 | A+B |
| [V-34](docs/vulnerabilities/V-34-gotodir-cleanup.md) | 评测前 `find|unlink; rm -rf *` 作用于可配置目录 | `gotoDir` 0x6658e | 🟠 | A |

### 网络与工程问题

| 编号 | 漏洞 | 位置 | 等级 | 证据 |
|---|---|---|---|---|
| [V-13](docs/vulnerabilities/V-13-ftp-plaintext.md) | FTP 明文（`PASS %s` 进日志） | `Login` 0x54120 | 🟠 | A |
| [V-14](docs/vulnerabilities/V-14-rlimit-max-inf.md) | 内存限制可解除 | 0x74ccd | 🔴 | A |
| [V-21](docs/vulnerabilities/V-21-compile-no-limit.md) | 编译期无 rlimit、无超时 | `CompileSrc` 0x74f60 | 🟠 | A |
| [V-22](docs/vulnerabilities/V-22-ftp-crlf.md) | FTP 命令 CRLF 注入 | FTP 层 | 🟡 | A |

---

### 触发前提分类（谁能让漏洞成立）

并非所有漏洞都「选手随便提交代码就能触发」。按触发前提分三类，便于评估实际风险：

| 类别 | 含义 | 条目 |
|---|---|---|
| **A. 选手单方面可触发** | 只需选手自己的程序，不需要任何特殊名字/配置 | V-01 V-02 V-03 V-04 V-05 V-06 V-07 V-14 V-15 V-16 V-17 V-20 V-21 V-24 V-26 V-27 V-28 V-29 V-30 V-31 |
| **B. 需特殊名字（名单/题包目录名/文件名）** | 名字字段被污染才能成立；选手不能自由命名自己的代码文件 | V-12 V-19 V-22 V-23 V-25 V-32 V-33 |
| **C. 需不可信服务端/题包/配置** | 连接不可信 FTP、加载被篡改的题包或配置文件 | V-08 V-08b V-09 V-10 V-11 V-13 V-18 V-34 |

关键点（与 [V-19](docs/vulnerabilities/V-19-gcc-injection.md)、[V-33](docs/vulnerabilities/V-33-playername-command-injection.md) 的说明一致）：

- 编译所用源文件名来自题包 CCL 配置（`CTaskInfo::getCcl(i)`），选手不能自由命名；
- 玩家名来自名单文件，由老师/平台录入，选手不可控；
- 因此 B 类漏洞属于「评测环境管理面」，需评测机被投毒、名单被替换或题包被篡改才成立。

各条目的「2.1 现实性说明」小节记录了对应的触发前提。

## 四、快速开始

### 1. 查看报告

- 项目总览：[docs/00-overview.md](docs/00-overview.md)（样本信息、执行链、审计方法、证据分级）
- 单条漏洞：[docs/vulnerabilities/](docs/vulnerabilities/)（共 35 篇）
- 与第三方材料的交叉复核：[docs/third-party-comparison.md](docs/third-party-comparison.md)
- 统一修复建议：[docs/remediation.md](docs/remediation.md)

### 2. 复现判分器漏洞（无需 Arbiter 主程序）

判分器是独立 ELF，可直接喂输入/输出/答案运行（**仓库不分发 Arbiter 官方二进制**，`filter/` 请从官方发行包提取或使用你自己的副本）：

```sh
# x86-64 主机直接运行；aarch64 主机用 qemu-x86_64 + amd64 sysroot
echo 1 > in.txt
echo 3 > ans.txt
echo nan > out.txt                        # 选手输出可以任意构造
filter/mlmn_float_1e in.txt out.txt ans.txt
cat /tmp/_eval.score                      # Right output!!! / 10
```

aarch64 主机需先准备 sysroot（详见 [docs/00-overview.md](docs/00-overview.md#42-复现环境)），或用仓库自带的脚本：

```sh
QEMU=/tmp/tools/usr/bin/qemu-x86_64 SYSROOT=/tmp/amd64-sysroot \
  bash scripts/run_matrix.sh
```

### 3. 编译 PoC

```sh
bash scripts/build_poc.sh
```

PoC 清单见 [poc/README.md](poc/README.md)，每个 PoC 文件头部注明了对应漏洞、原理与运行前提。

---

## 五、PoC 一览

| 文件 | 漏洞 | 作用 |
|---|---|---|
| [01_nan_bypass.cpp](poc/01_nan_bypass.cpp) | V-26 | 输出 `nan`，10 个浮点判分器满分 |
| [02_eps_loose.cpp](poc/02_eps_loose.cpp) | V-27 | 输出 3.09，借 eps=0.1 过关 |
| [03_s_type_confusion.cpp](poc/03_s_type_confusion.cpp) | V-28 | 演示 s 类按位模式比较 |
| [04_int_wrap.cpp](poc/04_int_wrap.cpp) | V-29 | 输出 ans+2³²，整数截断等价 |
| [05_read_ans.cpp](poc/05_read_ans.cpp) | V-02 | 读 `evaldata/*.ans` 抄答案后输出 |
| [06_symlink_out.cpp](poc/06_symlink_out.cpp) | V-03 | 把输出文件做成指向标准答案的符号链接 |
| [07_replace_filter.cpp](poc/07_replace_filter.cpp) | V-04 | 运行期覆盖工作目录内的 filter |
| [08_kill_judge.cpp](poc/08_kill_judge.cpp) | V-05 | `kill(getppid(), SIGKILL)` 杀评测器 |
| [09_fork_escape.cpp](poc/09_fork_escape.cpp) | V-06 | fork + setsid 逃逸出 wait 范围 |
| [10_mem_unlimit.cpp](poc/10_mem_unlimit.cpp) | V-14 | `setrlimit(RLIMIT_AS,{INF,INF})` 解除限制 |
| [11_proc_snoop.cpp](poc/11_proc_snoop.cpp) | V-15 | 读 `/proc/<ppid>/{environ,cmdline,mem}` |
| [12_fifo_hang.sh](poc/12_fifo_hang.sh) | V-30 | 把输出做成 FIFO，filter `fopen` 永久阻塞 |
| [13_default_minus1.cpp](poc/13_default_minus1.cpp) | V-31 | 空输出，答案 -1 时 14 个数值判分器满分 |
| [14_setuid_root.cpp](poc/14_setuid_root.cpp) | V-01 | root 启动场景下 `setuid(0)` 恢复 root euid |
| [15_playername_injection.sh](poc/15_playername_injection.sh) | V-33 | 演示玩家名拼入 `cp -rf` 后的命令截断（dry-run，不执行） |

其中判分类 PoC（01–04、13）已用**原版 filter** 在本机实测通过；其余为环境相关路径，需在真实评测目录下运行（见各文件头部注释）。

---

## 六、审计方法

| 证据等级 | 含义 | 对应产物 |
|---|---|---|
| **A 层** | `objdump -d` 指令级事实，地址可复核 | `evidence/disasm_*.txt` |
| **B 层** | 原版 ELF 直接运行实测 | `evidence/filter_matrix.txt`、`evidence/v31_default_minus1.txt` |
| **C 层** | 还原工程 / 第三方材料演示 | 不采用，仅作旁证（见 [third-party-comparison.md](docs/third-party-comparison.md)） |

所有判分类结论都以 **B 层**（原版二进制实测）为准，避免「还原代码与真实二进制不一致」导致的误判。

---

## 七、目录结构

```
arbiter-audit/
├── README.md                      # 本文件：项目介绍与导航
├── LICENSE
├── docs/
│   ├── 00-overview.md             # 背景、执行链、方法、环境
│   ├── third-party-comparison.md  # 与既有审计材料的交叉复核
│   ├── remediation.md             # 统一修复建议
│   └── vulnerabilities/           # 35 篇单漏洞详解
│       ├── V-01-setuid-order.md
│       ├── V-02-read-answer.md
│       └── ...
├── poc/                           # 15 个验证性 PoC 源码
├── evidence/                      # 反汇编片段与实测矩阵
├── fix/                           # 修复代码（三层）
│   ├── arbiter_harden.c           # LD_PRELOAD 运行时加固库
│   ├── safe_filter.c              # 安全判分器参考实现
│   ├── wrapper.sh                 # 启动封装（注入加固库 + 资源限制）
│   ├── arbiter_qt_original/       # 反汇编还原的 Qt5 工程（基线）
│   ├── arbiter_qt_fixed/          # 源码级修复版工程
│   ├── patches/                   # 统一 unified diff
│   ├── SOURCE_FIXES.md            # 漏洞→源码修改点对照表
│   ├── patch-notes.md             # 仅有二进制时的修改清单
│   └── tests/                     # 加固/判分器自测
└── scripts/                       # 复现与构建脚本
```

> 修复代码分三层：源码级修复（`arbiter_qt_fixed/`，根治）、运行时加固库（`arbiter_harden.c`，兜底）、安全判分器（`safe_filter.c` / `tools/filter.cpp`）。用法与覆盖范围见 [fix/README.md](fix/README.md) 与 [fix/SOURCE_FIXES.md](fix/SOURCE_FIXES.md)。

---

## 八、免责声明

本项目仅用于**授权范围内的安全研究与教学**。审计对象为公开发布的评测软件，PoC 均为验证性最小程序，不含武器化代码。请勿将本文档内容用于未经授权的系统攻击或比赛作弊。

---

## 九、许可

**All Rights Reserved（保留所有权利）** —— 本项目**不是开源软件**，不授予任何使用、修改或分发权利。

未经作者事先书面许可，**禁止使用、复制、修改、分发、再分发及任何形式的再利用**（包括在任何真实比赛或实际评测环境中使用）。仅允许在本仓库中浏览阅读。完整条款见 [LICENSE](LICENSE)。
