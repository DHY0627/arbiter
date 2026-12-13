# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-33 玩家名未过滤直接拼入 `system()`（命令注入）

> 等级：🟠 中危（条件性）｜ 类别：命令注入 / 权限 ｜ 位置：`MyThread::evalPlayer` 0x654af ｜ 证据：A+B

## 1. 漏洞摘要

评测器把**玩家名**直接拼进 shell 命令模板 `cp -rf %s/%s/* ./`（0x99a47）后交给 `system()`（0x654af）。玩家名来自导入的名单文件，解析过程只按分隔符切分、**不做任何字符过滤**。名单里一个含 `;`、`$()`、反引号的名字即可在评测器权限下执行任意命令。

## 2. 触发原理

`evalPlayer` 内构造两条 shell 命令（同一函数还有 0x6544e、0x65836、0x65898 三处 `system`）：

```asm
65447:  lea    0x345e1(%rip),%rdi       ; "rm -rf *"
6544e:  call   system@plt
...
6545b:  lea    0x3305b(%rip),%r9       ; "players"
65462:  lea    0x345cf(%rip),%rcx      ; "%s/%s/day%d/%s"
65480:  call   __sprintf_chk@plt        ; <home>/players/day<N>/<player>
...
6549e:  lea    0x345a2(%rip),%rcx      ; "cp -rf %s/%s/* ./"
654a5:  call   __sprintf_chk@plt
654af:  call   system@plt
```

数据来源链：

1. `MainWindow::importPlayerSlot`（0x1da60）用 `QFileDialog` 选名单文件；
2. → `CPlayerInfo::importPlayerInfo` @0x6a040：`QFile`+`QTextStream` 逐行 `readLine`，`QString::section` 按分隔符切出名字/学校，构造 `PlayerInfo(name, school)`，**无 `trimmed` 之外的过滤，无元字符校验**；
3. → 玩家表 → `MainWindow::evalSelectPlayersSlot`（0x203d5）填 `QList<evaldata> evallist`（元素 {id, 名字}）；
4. → `MyThread::run` @0x66620 遍历 evallist，逐项 `evalPlayer(name, id, ...)`。

名字含 shell 元字符时，`system("cp -rf /path/players/day1/a;id/* ./")` 中的 `;` 直接截断命令并执行 `id`（以评测器 uid；评测器 root 启动时即 root）。

## 2.1 现实性说明：选手无法控制名单名字（据此降级为条件性）

**先承认正确的部分**：玩家名来自名单文件，选手本人无法控制自己的名字；若名单由老师手工录入，名字通常是普通汉字/字母，V-33 对「普通选手作弊」不可用。因此本条降级为 🟠 条件性：只有名单文件本身可被污染时才成立（FTP 下载名单、共享目录、Excel 导出 CSV、多用户评测机上他人可写）。

「评测器必须先读到选手程序，所以文件名一定合规」这一辩护仍不成立，原因有三，且每一条都有反汇编依据：

1. **玩家名不是从文件系统扫描来的，而是来自名单**。`evalPlayer` 开头用 `QString::append` 拼出 `<home>/players/day<N>/<player>`，然后调 `QDir::mkdir(path)`（0x64ae9、0x6515a）**按名单里的名字创建玩家目录**——即目录名由名单决定，不是反过来。
2. **「合法文件名」本来就允许 shell 元字符**。Linux 文件名只禁止 `/` 和 `\0`；`;`、`$()`、反引号、空格、括号都是合法文件名字符，`QDir::mkdir("a;id")` 会正常创建目录，评测流程可以照常走下去。因此「文件名必须能对上选手程序」并不能把 `;` 挡在名单之外。
3. **注入点在读取选手程序之前**。`system("cp -rf ...")` 是评测器自己 `rm -rf *` 之后、编译/运行选手程序之前执行的；即使 `cp` 因名字被 shell 截断而失败，`;` 之后的命令也已经以评测器权限执行完毕——攻击者要的是命令执行（root 场景下留后门/改成绩），不是 cp 是否成功。

真正需要满足的前提只有一个：**攻击者能让名单文件带上含元字符的名字**（FTP 下载的名单、共享目录里的名单、Excel 导出的 CSV、多用户评测机上他人可写的名单文件），继而由老师在 GUI 中「导入选手名单」。对只想正常参赛、名字由老师录入的选手，本条不可用。

## 3. 触发过程

1. 构造名单文件（格式与官方导出名单一致），把某玩家名写成（该名字同时会成为玩家目录名，评测器用 `QDir::mkdir` 创建它）：
   `pwned;touch /tmp/arbiter_owned  #`
2. GUI「导入选手名单」→ 选中该玩家 → 「开始评测」。
3. `evalPlayer` 生成 `cp -rf <home>/players/day1/pwned;touch /tmp/arbiter_owned  #/* ./` 并 `system()`。
4. shell 先执行 `cp -rf .../pwned`（失败无妨），再执行 `touch /tmp/arbiter_owned`，其后内容被 `#` 注释。
5. `/tmp/arbiter_owned` 出现 → 命令注入成立。

更直接的载荷：`x;cp /bin/sh /tmp/sh;chmod 4755 /tmp/sh;`（root 下留 SUID shell）。

> B 层说明：注入链依赖评测器进程实际执行 `system`，可用 strace/进程观察确认 `cp -rf` 的 `execve`。仓库不提供针对真实评测环境的武器化脚本，见 `poc/15_playername_injection.sh`（仅演示命令拼接结果，不执行）。

## 4. 影响

- 评测器权限命令执行（root 启动时 = 全系统控制）。
- 至少可篡改成绩、删除评测目录、植入持久后门。
- 与 [V-01](V-01-setuid-order.md)（同 uid）叠加后，选手程序本身就等价于评测器权限。

## 5. 证据

- 反汇编（A）：`evidence/disasm_evalplayer_gotodir.txt`
- 字符串：0x99a47 `cp -rf %s/%s/* ./`、0x99a2f `rm -rf *`、0x99a38 `%s/%s/day%d/%s`、0x984bd `players`
- 同族模板（sampletest 0x75433/0x754b6/0x754e4）：0x99d77 `chmod +x ./%s`、0x99db1 `cp -f %s ./%s.in`、0x99dc2 `chmod 444 ./%s.in`、0x99df3 `./%s %s.in %s.out %s`——任务名同样未转义，属同一类注入面。

## 6. 修复建议

1. **禁止把任何数据拼进 `system()`**：用 `posix_spawn`/`execve` + 参数数组。
2. 若必须用 shell：对拼接字段做 `shell_quote()`（单引号包裹 + 转义单引号）。
3. 名单导入时对名字做白名单（字母/数字/下划线/常见汉字），拒绝 `; & | $ \` ( ) < > 空格` 等。
4. 评测器不以 root 启动。

## 7. 参考

- [V-12 `rm -rf` 注入](V-12-rm-rf-injection.md)、[V-25 adddir 注入](V-25-adddir-injection.md)、[V-19 gcc 模板注入](V-19-gcc-injection.md)
- [V-32 路径长度溢出](V-32-evalplayer-path-overflow.md)

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
