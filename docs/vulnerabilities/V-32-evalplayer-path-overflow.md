# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-32 评测路径无长度校验，超长路径使评测器 abort

> 等级：🟠 中危 ｜ 类别：评测流程 / 拒绝服务 ｜ 位置：`MyThread::evalPlayer` 0x64520 ｜ 证据：A

## 1. 漏洞摘要

`evalPlayer` 把「题目主目录 + 日期 + 玩家名 + 任务名」拼进 **1024 字节栈缓冲**，使用的 `__sprintf_chk` / `__strcpy_chk` 在源串 ≥ 0x400 字节时调用 `__chk_fail()` → `abort()`。任一字段超过约 1 KB（玩家名单行、主目录路径、题包目录名），评测器进程直接 SIGABRT 崩溃。

## 2. 触发原理

`evalPlayer` 内 4 处 `__strcpy_chk`（0x645fd、0x6467f、0x653fb、0x657cf）与 5 处 `__sprintf_chk`（0x65399、0x6586b、0x6588e 等）的目标缓冲均为 `sub $0x400` 的栈空间，长度参数硬编码 0x400：

```asm
65360:  mov    $0x400,%edx            ; maxlen
65365:  lea    0x34e1b(%rip),%r9       ; "result"
65379:  lea    0x34684(%rip),%rcx      ; "%s/%s/day%d/%s/%s.result"
65399:  call   __sprintf_chk@plt
...
653f1:  mov    $0x400,%edx
653fb:  call   __strcpy_chk@plt
```

拼接字段来源均无长度上限：

- 主目录：`CDayInfo::getHome()`（GUI「题目主目录」）
- 玩家名：导入的名单文件（`CPlayerInfo::importPlayerInfo` @0x6a040，QTextStream 逐行 `section`，无长度校验）
- 任务名：题包目录名（`setAllTask` 解析）

FORTIFY 包装检测到 `strlen(src) >= 0x400` 即 `__chk_fail()`，glibc 默认打印 `*** buffer overflow detected ***` 后 `abort()`。

## 3. 触发过程

1. 构造名单文件，某行玩家名长度 ≥ 1024 字节（例如 1100 个 `a`），通过 GUI「导入选手名单」载入。
2. 或把题目主目录配置为超长路径（如 1100 字符的深层目录名）。
3. 选中该玩家，点击「开始评测」。
4. `evalPlayer` 拼出超长路径 → `__sprintf_chk`/`__strcpy_chk` 触发 `__chk_fail` → `abort()`。
5. 评测器进程终止，界面消失，未完成的成绩丢失。

## 4. 影响

- 拒绝服务：单条超长记录即可让整场评测中断。
- 由于名单/主目录由组织者导入，也可被「恶意名单文件」或「恶意题包目录名」利用（评测机共享环境）。
- 崩溃时机在评测线程内，Qt 主线程随之退出，无任何保护/恢复。

## 5. 证据

- 反汇编（A）：`evidence/disasm_evalplayer_gotodir.txt`
- 字符串：0x99a04 `%s/%s/day%d/%s/%s.result`、0x99a38 `%s/%s/day%d/%s`、0x99a2f `rm -rf *`

## 6. 修复建议

1. 拼接前校验各字段长度（玩家名 ≤ 64、路径总长 ≤ 512），超限拒绝并报错。
2. 改用 `snprintf` / `QString` 动态分配，不再使用固定 1024 栈缓冲。
3. 名单导入时对名字做长度与字符白名单过滤。

## 7. 参考

- [V-33 玩家名命令注入](V-33-playername-command-injection.md)（同一拼接链的另一面）
- [V-34 评测前清理目录](V-34-gotodir-cleanup.md)

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
