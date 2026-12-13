# fix/ —— 漏洞修复代码

Arbiter Local 是闭源二进制，无法直接重新编译。本目录提供**三层互补的修复**：

| 层 | 文件 | 作用 | 可立即部署 |
|---|---|---|---|
| 运行时加固 | `arbiter_harden.c` → `libarbiter_harden.so` | LD_PRELOAD 拦截 libc，修复降权、注入、符号链接、FIFO、资源限制类问题 | ✅ 是 |
| 判分器替换 | `safe_filter.c` → `safe_filter` | 替换题包自带 filter，修复 NaN/eps/截断/空输出/FIFO 类判分漏洞 | ✅ 是 |
| 源码级修复 | `arbiter_qt_fixed/` + `patches/arbiter-qt-security.patch` | 在反汇编还原的 Qt5 工程上**直接改代码**，从根上消灭注入/越界/降权/资源限制类问题 | ✅ 可构建 |
| 编目与建议 | `patch-notes.md` | 若只有二进制、没有源码时的修改清单（现已被上一行取代） | 参考 |

> **源码级修复**：`arbiter_qt_fixed/` 是基于反汇编还原的完整 Qt5 工程，已修复
> V-01/V-03/V-08/08b/09/10/12/13/14/16/17/18/19/21/22/23/25/26~31/33/34 等
> 源码可表达的漏洞，详见 [`SOURCE_FIXES.md`](SOURCE_FIXES.md)。运行 `./build_fixed.sh`
> 可编译纯 POSIX 部分并跑判分器安全测试。
>
> ⚠️ **限制**：`LD_PRELOAD` 对 **setuid 二进制无效**。若 `arbiter_local` 带 setuid 位，
> 必须 `chmod u-s` 后由 root 直接启动，再通过 `wrapper.sh` 加载加固层。
> 若评测机必须保留 setuid 运行方式，请以 `patch-notes.md` 的源码修复为准。

## 快速开始

```bash
cd fix
./build.sh                 # 编译加固库 + 安全判分器并自测（无需 root）
./build_fixed.sh           # 编译源码级修复的 POSIX 部分 + 判分器安全测试
sudo ./wrapper.sh /path/to/arbiter_local   # 以 root 启动加固后的评测器
```

源码级修复（推荐，根治）：

```bash
cd fix
patch -p0 < patches/arbiter-qt-security.patch   # 应用到 arbiter_qt_original/
# 或在有 Qt5 开发环境的机器上直接构建修复版
cd arbiter_qt_fixed && mkdir build && cd build && cmake .. && make -j4
```

判分器替换（无法重编译时的兜底）：

```bash
# 把题包里的 filter 换成安全实现（接口：<input> <output> <answer>）
cp safe_filter /path/to/task/filter
chmod 0555 /path/to/task/filter
```

## 覆盖的漏洞

### arbiter_harden.so

| 漏洞 | 修复方式 |
|---|---|
| V-01 降权失败继续 | 拦截 `setuid/setgid/seteuid/setegid`，失败即 `_exit(126)`（仅真实 uid 仍为 0 时；普通用户部署放行，由源码层处理） |
| V-03 输出符号链接 | `fopen("...out","r")` 改为 `lstat`+`O_NOFOLLOW`+`S_ISREG` 校验 |
| V-12 / V-19 | `system()` 拦截 `;` `` ` `` `$` `\n` `\r` `&` 等元字符，拒绝执行 |
| V-14 硬限制 INFINITY | 拦截 `setrlimit(RLIMIT_AS)`，硬限制钳制为软限制值 |
| V-16 无 core 限制 | 构造函数设 `RLIMIT_CORE=0`，可配 `HARDEN_CPU`/`HARDEN_FSIZE` |
| V-17 score 可截断 | `/tmp/_eval.score` 的 `open` 强制 `O_NOFOLLOW\|O_CLOEXEC` |
| V-22 CRLF 注入 | 同 V-12（拒绝 `\r\n`） |
| V-25 adddir 注入 | 同 V-12 |
| V-30 FIFO 阻塞 | `fopen(...out,"r")` 先 `lstat` 判类型，FIFO 直接拒绝不阻塞 |
| V-33 名单名注入 | 同 V-12（拒绝 `;` 等） |

### safe_filter

| 漏洞 | 修复方式 |
|---|---|
| V-26 NaN 判对 | 严格 `strtod` + `isnan/isinf` 拒绝 |
| V-27 eps=0.1 | 默认相对误差 `1e-6`，可用 `SAFE_EPS` 调整且拒绝 ≥1e-2 的值 |
| V-28 float/整数类型混淆 | 统一用 `double` 解析读取 |
| V-29 32 位截断 | 整数用 `long long` 精确比较 |
| V-30 FIFO 阻塞 | `lstat` + `S_ISREG`，非普通文件直接判错 |
| V-31 空输出撞 -1 | 读失败即判错，无默认值 |
| V-03 符号链接 | `O_NOFOLLOW` 打开 |

### 需要系统配置或源码修复的（见 patch-notes.md）

V-02（答案同 uid 可读）、V-04（filter 可替换）、V-05（可杀评测器）、V-06（fork 逃逸）、
V-07（分数文件竞态）、V-08/V-08b/V-09/V-10/V-11/V-18（FTP/解析器内存安全）、
V-13（FTP 明文）、V-15（`/proc` 窥探）、V-20（全局状态竞争）、V-21（编译无超时）、
V-24（产物残留）、V-32（路径溢出）、V-34（清理误删）。

## 测试

`build.sh` 会运行两组自测：

1. **加固库**（`tests/test_harden.c`）：注入命令被拒、CRLF 被拒、正常 `|` 管道仍可用、
   score 符号链接被拒、FIFO 不阻塞、`RLIMIT_AS` 硬限制被钳制、`RLIMIT_CORE=0`。
2. **判分器**（`tests/test_filter.sh`）：整数/浮点/字符串正确与错误用例、
   `+2^32` 不等价、NaN/inf 判错、eps 0.1 不通过、空输出判错、FIFO/符号链接拒绝。

当前状态：两组测试**全部通过**（见 `build.sh` 输出）。

## 与文档的关系

- 漏洞原理与触发过程：`docs/vulnerabilities/V-*.md`
- 攻击代码：`poc/`
- 修复代码：本目录
- 修复后仍存在的风险：`patch-notes.md` 中未覆盖项（需源码/系统配置）
