# arbiter_local 反汇编还原工程 —— 安全加固版（源代码包）

本包是 **NOI Linux 2.0 评测器 `arbiter_local`** 的反汇编还原 Qt5 工程，以及
基于它完成的**源码级安全修复**。原程序为 x86-64 PIE、Qt5、未 strip；
还原工程来自逆向分析（类结构、函数边界、控制流），并非官方源码。

> 来源二进制：`/usr/local/arbiter/local/arbiter_local`
> （1,065,888 B，BuildID `cd86a576…`，Qt5 / 未 strip）

---

## 一、包内容

```
arbiter-qt-fixed-src/
├── README.md                     ← 本文件
├── arbiter_qt_original/          ← 原始还原工程（保留原缺陷，作为基线）
├── arbiter_qt_fixed/             ← 安全加固版（推荐，可直接构建）
├── patches/
│   └── arbiter-qt-security.patch ← 基线 → 加固版 的完整 diff（14 个文件）
├── SOURCE_FIXES.md               ← 漏洞 → 文件 → 修改点 → 验证 对照表
├── build_fixed.sh                ← 编译纯 POSIX 部分 + 跑判分器安全测试
├── build.sh                      ← 编译运行期加固库 LD_PRELOAD .so
└── runtime/                      ← 无法在源码层表达时的运行期兜底（附录）
    ├── arbiter_harden.c          ← LD_PRELOAD 加固库（降权自检/system 过滤/score 防跟随/RLIMIT 钳制）
    ├── safe_filter.c             ← 强化版判分器（C 源码，64 位精确比较）
    ├── wrapper.sh                ← 启动封装（注入 LD_PRELOAD）
    ├── patch-notes.md            ← 加固库 bug 记录与本机验证结果
    ├── README.md                 ← 三层修复总览（侧重运行期层）
    └── tests/                    ← 判分器/加固库测试用例
```

`arbiter_qt_original/` 与 `arbiter_qt_fixed/` 各自都是**独立完整工程**，
均含 `CMakeLists.txt`、`arbiter.pro`、`src/`、`tools/filter.cpp`、`examples/`。

---

## 二、构建

### 2.1 快速验证（无需 Qt）

```sh
cd arbiter_qt_fixed
./../build_fixed.sh        # 从包根执行：编译 core/secutil/filter + 7 项安全测试
```

预期输出：编译零告警，测试 7/7 PASS（正确 100 / nan→0 / 2³²+1→0 / 1.05 vs 1.0→0 /
空输出→0 / FIFO 不阻塞 / 符号链接拒绝）。

### 2.2 完整构建（需 Qt5）

```sh
cd arbiter_qt_fixed
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j4
./arbiter_local
```

依赖：Qt5 Core / Gui / Widgets / PrintSupport / Network（5.12+）。
也可用 qmake：`qmake arbiter.pro && make -j4`。

### 2.3 应用补丁（在原始工程上）

```sh
cd arbiter-qt-fixed-src
patch -p0 < patches/arbiter-qt-security.patch   # 应用到 arbiter_qt_fixed/
```

（补丁按 `diff -ruN arbiter_qt_original arbiter_qt_fixed` 生成，已在本包上
`--dry-run` 及实际应用双向验证。）

### 2.4 运行期兜底（可选，不依赖源码）

```sh
./build.sh                                   # 产出 libarbiter_harden.so
ARBITER_HARDEN_MODE=strict ./wrapper.sh       # 以加固库启动评测器
```

`LD_PRELOAD` 对 setuid 二进制不生效，故它只是补充手段，不能替代源码修复。

---

## 三、修复覆盖

已在源码层修复（详见 `SOURCE_FIXES.md`）：

| 类别 | 漏洞 | 修复手段 |
|---|---|---|
| 降权 | V-01 | `euid==0` 才切换：先组后户、失败 `_exit(126)`；普通用户运行保持自身身份 |
| 命令注入/路径 | V-12/19/22/23/25 | 全部 `system()` → `execvp` / 进程内 `QDir` 复制删除 |
| 资源限制 | V-14/16 | rlim_max 钳制；追加 CPU/CORE/FSIZE/NOFILE/NPROC |
| score 文件 | V-17/18/20 | 每次评测 `mkstemp` 私有文件 + `O_NOFOLLOW`，有界回填 |
| 字符串溢出 | V-08/08b/13/18/21/34 | 全部 `snprintf`/有界拷贝 |
| FTP | V-08b/09/10/13/21/34 | PASV 解析长度校验、拒 CRLF、口令不落日志 |
| 路径穿越 | V-33 | 玩家名/任务名/filter 名单分量校验 + realpath 越界校验 |
| 判分器 | V-26/27/28/29/30/31/03 | 拒 nan/inf、eps 1e-6、long long 精确比较、普通文件校验、失败即 0 分 |

**不在本包范围**：原程序栈布局类缺陷（32 位 `strcpy_chk`）无法在源码层表达；
V-02/04/05/06/07/11/15/20/24 依赖环境权限/隔离配置，源码只能消除部分
（见 `SOURCE_FIXES.md` 第三节）。

---

## 四、验证记录（本机）

| 项目 | 结果 |
|---|---|
| `g++ -c src/secutil.cpp` / `src/core.cpp`（-Wall -Wextra） | 通过，零告警 |
| `g++ -O2 tools/filter.cpp` | 通过 |
| 判分器安全测试 7 项 | 7/7 PASS |
| `patch -p0 --dry-run` | 通过（14 文件） |
| 加固库测试 | 10/10 PASS（见 runtime/patch-notes.md） |
| Qt 全量编译 | 未验证（本机无 Qt5 开发包，需在 NOI Linux 上编译） |

---

## 五、免责声明

本项目为安全研究/教学用途，还原对象为公开发布的评测器二进制。
请遵守相关法律法规，勿用于未经授权的系统。
