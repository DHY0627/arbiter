# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-11 readscorefile 裸 strcpy(path, line)

> 等级：🟠 中危 ｜ 类别：文件系统 ｜ 位置：`readscorefile` 0x75098 ｜ 证据：A

## 1. 漏洞摘要

读取分数文件第一行后用 `strcpy(path, line)` 拷回调用者缓冲；`path` 是调用者传入的固定大小数组，行长度由 filter 输出决定。攻击者控制 filter 输出即可溢出。

## 2. 触发原理

`readscorefile(path, score)`（0x74fd0）：

```
7503c: call getdelim        ; 读第一行（消息），长度不限
75085: call fscanf          ; 读分数
75098: call strcpy          ; strcpy(path, line) —— path 为调用者栈缓冲
```

`getdelim` 读入的整行（包括被攻击者控制的消息文本）被 `strcpy` 回写进 `path`。`sampletest` 传入的 `path` 是 0x400 字节左右的栈数组（同函数内其他 sprintf 缓冲），而 filter 输出行无长度上限。

由于 filter 可被替换（V-04）或分数文件可被改写（V-07），攻击者可让第一行超长，随后覆盖 `sampletest` 的栈。

## 3. 触发过程

1. 选手程序利用 V-04 替换 filter（或 V-07 写 `/tmp/_eval.score`）。
2. 伪造的 filter 输出一行超长文本作为「消息行」。
3. `readscorefile` 的 `getdelim` 读入超长行，`strcpy` 覆盖调用者栈缓冲。

## 4. 影响

从「选手程序」上下文溢出到「评测器进程」栈，可实现控制流劫持（Full RELRO + canary 下至少 DoS）。

## 5. PoC

- 无独立 PoC；可由 V-04 的伪造 filter 直接触发。

## 6. 修复建议

1. `getdelim` 设上限（如 512），`strcpy` 改 `strncpy` 并显式置 `\0`。
2. 校验消息行长度后才回写。

## 7. 参考

- 反汇编：`evidence/disasm_runUnderCtrl_part2.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
