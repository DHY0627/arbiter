# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-34 评测前清理命令作用于可配置目录（`find|unlink; rm -rf *`）

> 等级：🟠 中危 ｜ 类别：评测流程 / 破坏性操作 ｜ 位置：`MyThread::gotoDir` 0x66440 ｜ 证据：A

## 1. 漏洞摘要

评测线程启动时先 `gotoDir()`：把 `getHome() + "/tmp"` 拼进 256 字节缓冲后 `chdir`，**chdir 成功即执行** `system("find -name \"*\"|xargs -l1 unlink;rm -rf *")`。`getHome()` 来自 GUI 配置/题包，未校验目标是否为合法评测目录。若主目录被配置（或被恶意配置文件指定）为 `/`、`/home` 等敏感目录，评测一启动就以评测器权限递归删除该目录内容。

## 2. 触发原理

```asm
66467:  call   CDayInfo::getHome()
66540:  lea    0x33512(%rip),%r9       ; "tmp"
66549:  lea    0x31f75(%rip),%rcx      ; "%s/%s"
6655a:  call   __sprintf_chk@plt        ; <home>/tmp  → 0x100 缓冲
6657d:  call   chdir@plt
66587:  lea    0x334d2(%rip),%rdi       ; "find -name \"*\"|xargs -l1 unlink;rm -rf *"
6658e:  call   system@plt
```

注意：

- 该命令在 `chdir` **成功之后**执行，且发生在选手程序运行之前——是评测器「主动清理」；
- `find -name "*"|xargs -l1 unlink` 会删除**普通文件与符号链接**，`rm -rf *` 删除子目录；
- 对当前目录内的**符号链接不跟随**（`rm -rf` 与 `unlink` 都只删链接本身），但若 `<home>/tmp` 这个**目录项本身**是符号链接，`chdir` 会跟随它进入目标目录再清理。

`gotoDir` 失败（chdir 失败）时返回 0，`run()` 直接结束、不评测——说明设计意图是「清空工作目录后评测」，但没有任何路径校验或白名单。

## 3. 触发过程

1. 方式一（配置错误/恶意配置）：把「题目主目录」设为 `/home` 或 `/`，点击「开始评测」。
2. 方式二（符号链接）：在可控位置把 `<home>/tmp` 替换为指向目标目录的符号链接（需对 home 有写权限——与 [V-01](V-01-setuid-order.md) 同 uid 场景叠加时成立）。
3. `gotoDir` 拼接 `<home>/tmp` → `chdir` 成功 → `system("find ... unlink; rm -rf *")` 在目标目录执行。
4. 目标目录内容被以评测器权限删除（root 启动时灾难性）。

## 4. 影响

- 评测器权限下的递归删除（root 时毁坏系统）。
- 恶意题包/配置文件可携带 `home` 指向敏感目录，诱导评测器「自己删自己」。
- 与 [V-20](V-20-global-vars.md)（配置无校验）属同一信任缺陷的另一面。

## 5. 证据

- 反汇编（A）：`evidence/disasm_evalplayer_gotodir.txt`
- 字符串：0x99a60 `find -name "*"|xargs -l1 unlink;rm -rf *`、0x99a59 `tmp`、0x984c5 `%s/%s`

## 6. 修复建议

1. `getHome()` 返回值做规范化（`realpath`）并校验必须位于白名单根目录内，且不等于 `/`。
2. 拒绝对 `<home>/tmp` 是符号链接的情况（`lstat` 校验 `S_ISDIR` 且非链接）。
3. 清理范围限制为本次评测自己的子目录，不执行 `rm -rf *`。
4. 评测器不以 root 启动；`chdir` 用 `open(O_DIRECTORY|O_NOFOLLOW)` + `fchdir`。

## 7. 参考

- [V-01 降权顺序错误](V-01-setuid-order.md)、[V-20 全局/配置无校验](V-20-global-vars.md)
- [V-12 `rm -rf` 注入](V-12-rm-rf-injection.md)

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
