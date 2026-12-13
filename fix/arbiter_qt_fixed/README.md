# arbiter_local_qt —— 反汇编还原的 Qt5 工程（安全加固版）

> 目标：NOI Linux 2.0 自带评测器 `arbiter_local`
> 二进制：`/usr/local/arbiter/local/arbiter_local`（1,065,888 B，BuildID `cd86a576…`）
> 本工程把反汇编得到的类结构、函数逻辑整理成可构建的 Qt5 C++ 项目。

---

## 〇、这是修复版

本目录是**安全加固版**，原始还原工程（保留原缺陷的版本）见上层目录
`../arbiter_qt_original/`。与原始还原版的差异见 `../SOURCE_FIXES.md` 与
`../patches/arbiter-qt-security.patch`。

已修复：命令注入、降权失败静默、rlimit 硬限制、全局 score 文件竞争、
字符串溢出（FTP/score 消息）、路径穿越、判分器 NaN/eps/32 位截断等。
**未在源码层表达的原程序栈布局缺陷**（如 32 位 `strcpy_chk`）不在本工程范围，
运行期兜底见 `../arbiter_harden.c`。

---

## 一、项目结构

```
arbiter_qt_fixed/
├── CMakeLists.txt          Qt5 构建脚本（AUTOMOC，含加固编译选项）
├── arbiter.pro             qmake 工程文件
├── src/
│   ├── main.cpp            入口（对应 main 0x17b50）
│   ├── types.h             PlayerInfo/TeamInfo/TaskResult/TeamResult/ScoreTable
│   ├── core.h / core.cpp   评测原语（无 Qt，纯 POSIX，已加固）
│   ├── secutil.h / .cpp    【新增】安全工具层（execvp / 路径校验 / 私有文件）
│   ├── setupinfo.h/.cpp    CSetupInfo/CDayInfo/CTaskInfo/CPlayerInfo（含名字校验）
│   ├── ftp.h / ftp.cpp     GetByFTP（FTP 客户端，全部有界拷贝）
│   ├── stat.h / stat.cpp   MyStat/PlayerStat/TeamStat
│   ├── report.h / .cpp     CPrintReport/CFinalPrint
│   ├── thread.h / .cpp     MyThread（QThread，gotoDir 去 shell）
│   ├── mainwindow.h/.cpp   MainWindow（adddir 去 shell）
│   └── dialogs.h / .cpp    NewGameDlg/AddPlayerDialog/CFileIssueDlg/SelectDlg/ViewResultDialog
├── tools/filter.cpp        安全判分器（示例 fulltext_e）
└── examples/               演示题包
```

---

## 二、类与函数地址对照

### core.cpp（C 层，无 Qt）

| 函数 | 原版地址 |
|---|---|
| `GenCompCmd` | 0x74600 |
| `CompileSrc` | 0x74f60 |
| `runUnderCtrl` | 0x74a20 |
| `callfilter` | 0x75140 |
| `readscorefile` | 0x74fd0 |
| `sampletest` | 0x751d0 |
| `TaskTest` | 0x75850 |
| `set_ticker` | 0x74750 |
| `sig_evaluate` / `sig_child` | 0x745c0 / 0x745b0 |

### ftp.cpp（GetByFTP）

| 方法 | 原版地址 |
|---|---|
| `ConnectServer` | 0x53e70 |
| `ReadLine` | 0x53d80 |
| `ReadReply` | 0x53f10 |
| `CheckCode` | 0x540f0 |
| `Login` | 0x54120 |
| `Pasv` | 0x542c0 |
| `ParsePasvReply` | 0x54380 |
| `List` | 0x54870 |
| `GetDir` | 0x54b50 |
| `setDir` | 0x55310 |

### 其他

| 类/方法 | 原版地址 |
|---|---|
| `MainWindow::evalSelectPlayersSlot` | 0x20350 |
| `MainWindow::init_tmap` | 0x2a020 |
| `MainWindow::printselectedSlot` | 0x7be80 |
| `MainWindow::gradeStatPBSlot` | 0x7d840 |
| `MainWindow::adddir` | 0x93910 |
| `MainWindow::showAllPlayerSlot` | 0x1d7b50 附近 |
| `MyThread::run` | 0x66620 |
| `MyThread::evalPlayer` | 0x64520 |
| `MyThread::gotoDir` | 0x66440 |
| `PlayerStat::setAllTask` | 0x5f640 |
| `TeamStat::getScores` | 0x87fe0 |
| `CPrintReport::getScoreFromFile` | 0x6ebd0 |
| `CPrintReport::drawTable` | 0x6cc30 |

---

## 三、构建

依赖：Qt5 Core / Gui / Widgets / PrintSupport / Network（5.12+），CMake 或 qmake。

### 方式一：CMake（推荐）

```sh
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j4
./arbiter_local
```

### 方式二：qmake

```sh
qmake arbiter.pro
make -j4
./arbiter_local
```

### 只验证纯 POSIX 部分（无需 Qt）

```sh
g++ -std=c++17 -Wall -Wextra -D_GNU_SOURCE -c src/secutil.cpp -o /tmp/secutil.o
g++ -std=c++17 -Wall -Wextra -D_GNU_SOURCE -c src/core.cpp   -o /tmp/core.o
g++ -std=c++17 -O2 -o /tmp/filter tools/filter.cpp
```

### 判分器安全测试

```sh
../build_fixed.sh     # 编译 core/secutil/filter 并跑 7 项安全测试
```

---

## 四、修复对照

完整对照表见 `../SOURCE_FIXES.md`。摘要：

| 类别 | 修复 |
|---|---|
| 命令注入（V-12/19/22/23/25） | 所有 `system()` 改为 `execvp`/进程内复制 |
| 降权（V-01） | `euid==0` 才切换：先组后户、失败 `_exit(126)`、`setuid(0)` 自检；普通用户运行保持自身身份 |
| 资源限制（V-14/16） | 硬限制=软限制，追加 CPU/CORE/FSIZE/NOFILE/NPROC |
| score 文件（V-17/20） | 每次评测 `mkstemp` 私有文件 + `O_NOFOLLOW` |
| 字符串溢出（V-08/08b/13/18/21/34） | 全部 `snprintf`/有界拷贝 |
| 路径穿越（V-33） | 玩家名/任务名/filter 名单分量校验 + realpath 越界校验 |
| 判分器（V-26~31） | 拒 nan/inf、eps 1e-6、long long 精确比较、普通文件校验 |

---

## 五、安全研究用途声明

本工程仅用于安全研究与教学，还原对象为公开发布的评测器二进制。
请勿用于未经授权的系统。
