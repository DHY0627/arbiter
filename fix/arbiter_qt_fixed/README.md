# arbiter_local_qt —— 反汇编还原的 Qt5 工程

> 目标：NOI Linux 2.0 自带评测器 `arbiter_local`
> 二进制：`/usr/local/arbiter/local/arbiter_local`（1,065,888 B，BuildID `cd86a576…`）
> 本工程把反汇编得到的类结构、函数逻辑整理成可构建的 Qt5 C++ 项目。

---

## 一、项目结构

```
arbiter_qt/
├── CMakeLists.txt          Qt5 构建脚本（AUTOMOC）
├── arbiter.pro             qmake 工程文件
├── src/
│   ├── main.cpp            入口（对应 main 0x17b50）
│   ├── types.h             PlayerInfo/TeamInfo/TaskResult/TeamResult/ScoreTable
│   ├── core.h / core.cpp   评测原语（无 Qt，纯 POSIX）
│   ├── setupinfo.h/.cpp    CSetupInfo/CDayInfo/CTaskInfo/CPlayerInfo
│   ├── ftp.h / ftp.cpp     GetByFTP（FTP 客户端）
│   ├── stat.h / stat.cpp   MyStat/PlayerStat/TeamStat
│   ├── report.h / .cpp     CPrintReport/CFinalPrint
│   ├── thread.h / .cpp     MyThread（QThread）
│   ├── mainwindow.h/.cpp   MainWindow
│   └── dialogs.h / .cpp    NewGameDlg/AddPlayerDialog/CFileIssueDlg/SelectDlg/ViewResultDialog
├── tools/filter.cpp        filter 独立实现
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

### 方式一：CMake（推荐）

```sh
mkdir build && cd build
cmake .. -DCMAKE_PREFIX_PATH=/usr/lib/x86_64-linux-gnu/cmake
make -j4
./arbiter_local
```

### 方式二：qmake

```sh
qmake arbiter.pro
make -j4
./arbiter_local
```

依赖：Qt5 Core / Gui / Widgets / PrintSupport / Network（5.12+）

---

## 四、还原程度说明

| 模块 | 程度 | 说明 |
|---|---|---|
| core（评测链路） | **完整** | 逐指令还原，含原有缺陷 |
| ftp（GetByFTP） | **完整** | 含裸 strcpy、32 字节缓冲等缺陷 |
| setupinfo | **功能等价** | 配置文件解析按原格式实现 |
| stat（统计） | **主要逻辑** | 接口完整，聚合算法简化 |
| report（报表） | **接口完整** | PDF 绘制用 Qt 重写 |
| thread | **完整** | 调用 core 层 |
| mainwindow | **关键槽完整** | 165 个方法中还原了主要槽，其余为骨架 |
| dialogs | **接口完整** | 5 个对话框，UI 用 Qt 重建 |

**原程序的缺陷被刻意保留**（这是还原工程，不是修复工程）：

- `ParsePasvReply` 的裸 `strcpy` 与 32 字节 host 缓冲
- `readscorefile` 的 `strcpy(path, line)`
- `adddir` / `evalPlayer` 的 `system()` 命令拼接（无引号）
- `gotoDir` 的 `find -name "*"|xargs -l1 unlink`
- rlimit 只设 AS 与 CORE，`rlim_max = INF`
- setuid/setgid 顺序

---

## 五、构建验证记录

容器内用 rootfs 的 Qt5 头文件与 moc 验证：

```
moc 5.12.8      → 生成 moc_mainwindow/moc_dialogs/moc_thread
g++ -c 全部 12 个编译单元 → 0 error
```

**链接未在容器内完成**：rootfs 的 Qt 库 `DT_RPATH` 指向 `/lib/x86_64-linux-gnu`，宿主机该路径不存在，`ld` 无法解析 `libm.so.6`。在有完整 Qt5 开发环境（NOI Linux）的机器上可直接 `cmake && make`。

---

## 六、与原版二进制的关系

- 类名、方法名、参数类型来自 `nm -C` 符号表
- 函数体逻辑来自 `objdump -d` 反汇编
- 常量（eps=0.1、缓冲 512、0xc8 等）来自 `.rodata` 与栈帧分析
- 命令模板（`cp -rf %s/%s/* ./` 等）来自 `.rodata` 字符串

---

## 七、安全研究用途声明

本工程仅用于安全研究与教学，还原对象为公开发布的评测器二进制。
请勿用于未经授权的系统。
