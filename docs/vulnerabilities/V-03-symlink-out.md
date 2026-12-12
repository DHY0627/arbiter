# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-03 输出文件符号链接被 filter 跟随

> 等级：🔴 高危 ｜ 类别：文件系统 ｜ 位置：`sampletest` 0x7555d–0x755cb + filter `fopen(out,"r")` ｜ 证据：A+B

## 1. 漏洞摘要

评测器在运行选手后**不删除**工作目录里的 `./<task>.out`，filter 直接以 `fopen(out,"r")` 打开它，既不使用 `O_NOFOLLOW` 也不校验 `S_ISREG`。选手程序在退出前把该路径做成指向标准答案的符号链接，filter 就会读到答案文件并判对。

## 2. 触发原理

关键事实（A 层）：

- `sampletest` 在 `runUnderCtrl`（0x7555d）之后**并没有** `unlink(out)`；唯一的 `unlink` 调用（0x7559c）参数是常量 `0x99d66 = "/tmp/_eval.score"`，用于删除旧的分数文件。
- filter 的 `fopen` 打开路径由参数传入（`./<task>.out`），libc 的 `fopen` 默认跟随符号链接，也不检查目标是否为普通文件。

因此选手程序在运行期间执行：

```c
unlink("./<task>.out");
symlink("evaldata/<task>1.ans", "./<task>.out");
```

之后退出。评测器不做清理，filter 打开 `./<task>.out` 时读到的是标准答案内容。

同类问题还有 `access(out)` 与后续 `fopen` 之间的 TOCTOU（先检查再使用）。

## 3. 触发过程

1. 选手程序通过 `./<task>.in` 自动认题（同 PoC 05 的方法）得到对应 `.ans` 路径。
2. 运行期间 `unlink("./<task>.out")` 再 `symlink(答案路径, "./<task>.out")`。
3. 程序退出，评测器 `runUnderCtrl` 返回，**不删除**该文件。
4. `callfilter` 调用 `./filter <task>.in <task>.out <答案>`，filter 打开 `out` 读到符号链接目标（答案文件）。
5. 判分器比较「选手输出」与「标准答案」，两者相同 → 判对满分。

## 4. 影响

选手程序无需知道题意，只需一次 symlink 即可让评测器用自己的答案文件判自己正确。

## 5. PoC

- `poc/06_symlink_out.cpp`：自动认题后创建 `./<task>.out` → 标准答案的符号链接。
  运行前提：真实评测目录；工作目录可写（V-01 导致同 uid）；filter 未做 `O_NOFOLLOW` 校验。

## 6. 修复建议

1. filter 打开输出文件时使用 `open(out, O_RDONLY|O_NOFOLLOW)` + `fstat` 校验 `S_ISREG`，拒绝符号链接与特殊文件。
2. 评测器在 `runUnderCtrl` 之后先 `lstat` 校验 `.out` 不是符号链接，再交给 filter。
3. 更彻底：选手输出通过管道/文件描述符传递，而不是工作目录中的路径。

## 7. 参考

- 反汇编：`evidence/disasm_filter_mlmn_float_1e.txt`（filter 打开 out 的方式）

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
