# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-31 默认值 -1 碰撞（答案 = -1 时空输出判对）

> 等级：🟠 中危 ｜ 类别：判分正确性 ｜ 位置：`mlmn_*`/`mlsn_*`/`*_int_e` 的变量初值 `-1` ｜ 证据：B+A

## 1. 漏洞摘要

数值判分器把读入变量初始化为 -1；选手输出为空时 `fscanf` 失败、变量保持 -1；若标准答案恰为 -1，差值 0 → 判对。14 个数值判分器中招。

## 2. 触发原理

数值判分器在反汇编中可见把比较变量初始化为 `-1`：

```
slmn_float_1e:
13cc: movq $-1,-0x18(%rbp)   ; y = -1
13d4: movq $-1,-0x10(%rbp)   ; x = -1
145c: call fscanf            ; fscanf(fpout,"%f",&x) 失败时不写 x
```

当选手输出文件为**空**（或无法解析为数字）时，`fscanf` 返回 0、变量不被写入，仍保持 `-1`。若标准答案也是 `-1`，比较差值为 0 → 判对。

实测（答案 = -1，输出空文件）：**14 个数值判分器**判 Right/10：

| 判分器 | 结果 |
|---|---|
| `mlmn_float_1e~5e`（5 个） | Right / 10 |
| `mlsn_float_1e~5e`（5 个） | Right / 10 |
| `mlmn_int_e`、`mlsn_int_e` | Right / 10 |
| `slmn_int_e`、`slsn_int_e` | Right / 10 |
| `slmn/slsn_float_*`、`fulltext_e`、`mlss_*`、`slss_*`、`network_e` | differs / 0 |

现实意义：图论/最短路类题目「无解输出 -1」非常常见。若某测试点答案恰为 -1，选手交一个什么都不输出的程序即可拿该点满分——甚至不需要知道题。

## 3. 触发过程

1. 选手程序不做任何计算，直接退出（不写 out 或写空文件）。
2. filter `fscanf` 失败，变量保持初值 -1。
3. 答案文件内容为 -1 时，比较相等 → 判对。
4. 对答案非 -1 的测试点依然判错，但「答案为 -1」的测试点白拿。

## 4. 影响

答案 -1 的测试点可零成本满分；污染评测结果。

## 5. PoC

- `poc/13_default_minus1.cpp`：空输出程序。
- 实测：空输出 + ans=-1 → `Right output!!! / 10`（`evidence/v31_default_minus1.txt`）。

## 6. 修复建议

1. 变量不预初始化为 -1，或初始化为哨兵值（如 `INT_MIN`）并在 `fscanf` 失败时直接判错。
2. 检查 `fscanf` 返回值，失败即判错。

## 7. 参考

- 反汇编：`evidence/disasm_filter_slmn_float_1e.txt`、`evidence/disasm_filter_mlmn_int_e.txt`
- 实测：`evidence/v31_default_minus1.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
