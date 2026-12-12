# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-17 任意文件截断（open O_TRUNC 跟随符号链接）

> 等级：🟠 中危 ｜ 类别：文件系统 ｜ 位置：`callfilter` 0x75171 ｜ 证据：A

## 1. 漏洞摘要

`open("/tmp/_eval.score", O_RDWR|O_CREAT|O_TRUNC)` 使用固定路径且未加 `O_NOFOLLOW`。若攻击者事先把该路径做成指向任意文件的符号链接，评测器打开时会把目标文件截断为 0 字节。

## 2. 触发原理

`callfilter`：

```
75171: call open@plt     ; open("/tmp/_eval.score", 0x242=O_RDWR|O_CREAT|O_TRUNC, 0600)
```

`O_TRUNC` 会清空目标文件；`O_NOFOLLOW` 未设置，因此符号链接被跟随。由于路径固定、目录 `/tmp` 全局可写（sticky 位只防删除/重命名他人文件，攻击者可创建**自己的**同名链接），同 uid 选手或 V-06 的孙进程可在 `unlink` 之后的窗口内放置 `/tmp/_eval.score -> 目标文件`。

`unlink`（0x7559c）先删除旧文件，随后 `open` 创建，二者之间的窗口就是攻击机会。

## 3. 触发过程

1. 选手程序（或后台孙进程）监视 `/tmp/_eval.score` 是否被删除。
2. 删除发生后立刻 `symlink("目标文件", "/tmp/_eval.score")`。
3. `callfilter` 的 `open(O_RDWR|O_CREAT|O_TRUNC)` 跟随链接，把目标文件截断为 0 字节。
4. 若目标是评测器配置/答案/日志，造成破坏（答案被清空后 filter 无法判分等）。

## 4. 影响

任意同 uid 文件被截断（内容丢失）；可用于破坏答案/日志、干扰评测。

## 5. PoC

- 无独立 PoC；与 V-07 的竞态窗口相同，需要后台进程配合。

## 6. 修复建议

1. `open(..., O_CREAT|O_EXCL|O_NOFOLLOW)`；或 `mkstemp` 随机名。
2. 创建后 `fstat` 校验 `S_ISREG` 且 `st_nlink==1`。

## 7. 参考

- 反汇编：`evidence/disasm_callfilter.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
