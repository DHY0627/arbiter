# V-28 s 类判分器类型混淆（%f 写 4 字节，按 8 字节整数比较）

> 等级：🟠 中危 ｜ 类别：判分正确性 ｜ 位置：`slmn_float_1e` 0x13cc–0x14a7 ｜ 证据：B+A

## 1. 漏洞摘要

s 类判分器用 `fscanf("%f", &x)` 写入 4 字节 float，却按 8 字节整数读取并做差，再转 double 与 eps 比较。eps 完全失效，实际是位模式精确匹配。

## 2. 触发原理

`slmn_float_1e`（A 层）：

```
13cc: movq $-1,-0x18(%rbp)   ; y 初始化 -1
13d4: movq $-1,-0x10(%rbp)   ; x 初始化 -1
145c: call fscanf            ; fscanf(fpout,"%f",&x) 只写 4 字节
147b: call fscanf            ; fscanf(fpans,"%f",&y)
1480: mov  -0x18(%rbp),%rdx  ; 按 8 字节读 y
1484: mov  -0x10(%rbp),%rax  ; 按 8 字节读 x
148e: cvtsi2sd %rax,%xmm0    ; 位模式差转 double
149f: comisd [eps]
14a7: jbe
```

`%f` 写 4 字节，变量槽是 8 字节（初值 -1，即 `0xffffffffffffffff`）。比较时把两个 8 字节槽当作**整数**做差（`cvtsi2sd`），得到的是 float 位模式的整数差，再与 eps（0.1）比较。

效果：

- `3.0000001` 与 `3.0` 的 float 位模式相同 → 判对（实测）；
- `3.5` 位模式差远大于 eps → 判错（实测）；
- `nan` → 判错（实测）。

意味着 s 类判分器实际上是「float 位模式精确匹配」，eps 形同虚设。对正常选手是**误判**风险（微小舍入差异被判错），对攻击者无直接收益，但说明判分器实现不可靠。

## 3. 触发过程

1. 选手输出与标准答案浮点值在数学上相等、但位模式不同（如不同舍入）。
2. 位模式差转整数后超过 0.1 → 判错。
3. 或相反：位模式相同（3.0000001 vs 3.0）→ 判对，即使数学上不相等。

## 4. 影响

正常选手可能被误判；判分结果不可靠。

## 5. PoC

- `poc/03_s_type_confusion.cpp`：演示输出与答案位模式一致的浮点。
- 实测：`slmn_float_1e` 对 `3.0000001` 判对、`3.5` 判错、`nan` 判错（`evidence/filter_matrix.txt`）。

## 6. 修复建议

1. 统一用 `double` 解析（`%lf`），并用 `fabs` 做浮点比较而非位模式整数差。
2. 移除 s 类的「严格」与 m 类的「宽松」两套不一致实现。

## 7. 参考

- 反汇编：`evidence/disasm_filter_slmn_float_1e.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
