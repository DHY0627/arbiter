# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-18 readscorefile 无界拷贝（getdelim → strcpy）

> 等级：🟠 中危 ｜ 类别：内存安全 ｜ 位置：`readscorefile` 0x7503c → 0x75098 ｜ 证据：A

## 1. 漏洞摘要

与 V-11 同源但侧重「无长度上限」：`getdelim` 读入任意长度行后 `strcpy` 到固定缓冲，filter 输出可被完全控制时溢出。

## 2. 触发原理

`readscorefile` 的 `getdelim(&line, &size, '\n', fp)` 允许行长度无限增长（`size` 由 `getdelim` 自行 realloc），随后 `strcpy(path, line)` 把整行拷进调用者缓冲。`path` 是 `sampletest` 栈上的 0x400 字节数组。

与 V-11 的区别：V-11 关注「裸 strcpy 无校验」，V-18 关注「输入行本身无上限」——两者组合即栈溢出。

## 3. 触发过程

同 V-11：伪造 filter/分数文件输出超长消息行 → `getdelim` 读入 → `strcpy` 溢出。

## 4. 影响

评测器栈溢出（DoS 或控制流劫持）。

## 5. PoC

- 无独立 PoC；由 V-04 的伪造 filter 触发。

## 6. 修复建议

1. `getdelim` 读入后先检查长度是否 ≤ 调用者缓冲容量。
2. 改用 `strncpy` 并显式 NUL。

## 7. 参考

- 反汇编：`evidence/disasm_runUnderCtrl_part2.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
