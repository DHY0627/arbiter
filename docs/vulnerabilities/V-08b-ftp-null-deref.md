# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-08b ParsePasvReply 空指针写（strchr 不判 NULL）

> 等级：🟡 低危 ｜ 类别：内存安全 ｜ 位置：`ParsePasvReply` 0x543ea 之后 ｜ 证据：A

## 1. 漏洞摘要

逗号分割用 `strchr` 定位，返回值未判 NULL 即继续使用；响应中缺少足够逗号时解引用空指针导致崩溃。

## 2. 触发原理

`ParsePasvReply` 依赖固定的逗号分隔格式：

```
543c9: call strchr@plt
543ea: call strchr@plt     ; 若第一个 strchr 返回 NULL，第二次调用/后续使用会崩溃
```

`strchr` 的返回值直接作为后续指针使用，没有 `test rax,rax` / 分支保护。当 FTP 服务器返回格式错误（如 `227 Entering Passive Mode` 无括号或逗号不足）时，解引用 NULL 导致 SIGSEGV。

## 3. 触发过程

1. 客户端发起 PASV，攻击者服务器返回 `227 OK`（无括号/逗号）。
2. `strchr` 返回 NULL。
3. 后续代码使用该指针 → 空指针解引用崩溃。

## 4. 影响

评测器崩溃（DoS）；与 V-08 同源（FTP 解析不可信）。

## 5. PoC

- 无独立 PoC，环境相关；构造畸形 `227` 响应即可复现。

## 6. 修复建议

同 V-08：解析每个 `strchr` 返回值并校验格式。

## 7. 参考

- 反汇编：`evidence/disasm_ParsePasvReply.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
