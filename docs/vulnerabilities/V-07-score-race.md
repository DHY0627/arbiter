# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-07 分数文件竞态（固定路径 /tmp/_eval.score）

> 等级：🟠 中危 ｜ 类别：文件系统 ｜ 位置：`callfilter` 0x75171 + `readscorefile` 0x74fd0 ｜ 证据：A

## 1. 漏洞摘要

分数文件路径固定为 `/tmp/_eval.score`，先 `unlink` 再由 `callfilter` 以 `O_TRUNC` 打开；选手在打开的窗口期内可以提前创建同名文件/符号链接，或让后台进程在 `system()` 执行期间改写它，从而控制读到的分数。

## 2. 触发原理

流程（A 层）：

```
sampletest 0x7559c unlink("/tmp/_eval.score")          ; 先删旧文件
callfilter 0x75171 open("/tmp/_eval.score", O_RDWR|O_CREAT|O_TRUNC, 0600)
sampletest 0x755dd readscorefile("/tmp/_eval.score", &score)
```

问题：

- 路径**固定**且可预测，`0600` 只限制其他用户，同 uid 的选手进程完全可写；
- `unlink` 与 `open` 之间存在窗口期，攻击者（选手程序或 V-06 留下的孙进程）可在此期间创建符号链接 `/tmp/_eval.score -> 目标文件`，使 `open(O_TRUNC)` 截断/覆盖目标（V-17）；
- `open` 之后到 `readscorefile` 之前，后台进程可直接改写文件内容，把分数改成 10；
- filter 以 `system()` 执行，`system()` 会 fork 一个 shell 子进程，攻击者若能在该 shell 运行期间写入文件，同样生效。

## 3. 触发过程

1. 选手程序（或它 fork 的孙进程）持续监视 `/tmp/_eval.score`。
2. `sampletest` 删除旧文件后、`callfilter` 打开前，快速创建 `/tmp/_eval.score` 符号链接或预写满分内容。
3. filter 执行后，`readscorefile` 读到攻击者控制的内容：
   - 若预写 「`Right output!!!`\n`10`」，直接满分；
   - 若链接到任意文件，`O_TRUNC` 会截断目标（V-17）。
4. 另一种变体：后台进程在 `readscorefile` 完成前把分数改为 10。

## 4. 影响

分数完全由选手控制；配合符号链接可篡改任意同 uid 文件（V-17）。

## 5. PoC

- 无独立 PoC；可用 `poc/09_fork_escape.cpp` 的孙进程思路组合实现（监视/重建 `/tmp/_eval.score`）。
- 也可用 `poc/07_replace_filter.cpp` 的思路（伪造 filter 输出两行）达到同样效果，但那是 V-04 的独立成因。

## 6. 修复建议

1. 分数文件使用 `mkstemp("/tmp/arbiter_score.XXXXXX")` 生成随机名，并保持 fd 打开，避免路径竞态。
2. filter 输出直接通过管道/临时 fd 传给评测器，不再落盘。
3. 若必须落盘，用 `open(..., O_CREAT|O_EXCL|O_NOFOLLOW)` 创建并校验 `st_uid`/`st_nlink==1`。

## 7. 参考

- 反汇编：`evidence/disasm_callfilter.txt`、`evidence/disasm_runUnderCtrl_part2.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
