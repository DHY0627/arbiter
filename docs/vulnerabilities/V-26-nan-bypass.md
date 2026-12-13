# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-26 NaN 绕过浮点判分器（10 个 m 类判分器全部满分）

> 等级：🔴 高危 ｜ 类别：判分正确性 ｜ 位置：filter `mlmn_float_1e~5e` / `mlsn_float_1e~5e` 的 `comisd` + `jbe` ｜ 证据：B+A

## 1. 漏洞摘要

浮点判分器用 `comisd` 比较 `fabs(out-ans)` 与 eps，NaN 参与比较时置 ZF=PF=CF=1，`jbe` 恒成立 → 判对。选手程序只需 `printf("nan")`。

## 2. 触发原理

`mlmn_float_1e` 的比较核心（0x149a–0x14bf）：

```
149a: movss  -0x14(%rbp),%xmm0    ; a = 选手输出
149f: movss  -0x10(%rbp),%xmm1    ; b = 标准答案
14a4: subss  %xmm1,%xmm0          ; a - b
14a8: movss  0xc80(%rip),%xmm1    ; 0x7fffffff 掩码
14b0: andps  %xmm1,%xmm0          ; fabs(a-b)
14b7: comisd 0xc81(%rip),%xmm0    ; 与 eps(0x2140 = 0.1) 比较
14bf: jbe    ...                  ; CF=1 或 ZF=1 → 判对
```

`comisd` 的语义：只要任一操作数是 **NaN**，就置 `ZF=PF=CF=1`（unordered）。于是：

- `nan - ans = nan`，`fabs` 后仍是 NaN；
- `comisd nan, eps` 后 `CF=1`，`jbe` 成立 → 判对；
- 永远走不到「数值不等」的判错分支。

覆盖范围（B 层实测）：`mlmn_float_1e~5e`、`mlsn_float_1e~5e` 共 **10 个** m 类浮点判分器。`slmn/slsn_float_*`（按位模式比较）不受影响。

这是**不需要任何题目知识**的一行利用，且对「答案正确」的题目同样有效（比赛自测场景下可以白拿满分）。

## 3. 触发过程

1. 选手程序不实现任何算法，直接输出 `nan`（或 `NAN`、`nan(...)` 等能解析为 NaN 的写法）。
2. 评测器运行程序，把 stdout 写入 `./<task>.out`。
3. filter 打开 out 和 ans，进入上述比较：`fabs(nan - ans) = nan`，`comisd` 置 `CF=1`，`jbe` 判对。
4. `/tmp/_eval.score` 写入 `Right output!!! / 10`。

## 4. 影响

10 个浮点判分器上零成本满分；污染判分结果，可用于比赛作弊或证明判分器不可信。

## 5. PoC

- `poc/01_nan_bypass.cpp`：`printf("nan")`。
- 实测（原版 `mlmn_float_1e`，答案 = 3）：

  | 输出 | 判定 | 分数 |
  |---|---|---|
  | `3` | Right | 10 |
  | `4` | differs | 0 |
  | `nan` | **Right** | **10** |
  | `inf` | differs | 0 |

- 复现命令见 [README](../../README.md) 与 [00-overview](../00-overview.md#42-复现环境)。

## 6. 修复建议

1. 判分前用 `isfinite()`/`isnan()` 拦截 NaN 与 Inf。
2. 比较改为显式否定式：`if (fabs(a-b) > eps) fail;`（注意 NaN 在 `>` 中为真，可正确判错）。
3. 统一用 `double` 解析并用 `strtod` 校验输入合法性。

## 7. 参考

- 反汇编：`evidence/disasm_filter_mlmn_float_1e.txt`
- 实测：`evidence/filter_matrix.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
