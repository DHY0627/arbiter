# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-08 ParsePasvReply 栈溢出（host 32 字节 + 无界 strcpy）

> 等级：🔴 高危 ｜ 类别：内存安全 ｜ 位置：`ParsePasvReply` 0x54408 ｜ 证据：A

## 1. 漏洞摘要

FTP 被动模式响应解析时，把 `227` 响应中的 host 段 `strcpy` 到 32 字节栈缓冲，无长度检查。恶意 FTP 服务器（或中间人）一条超长响应即可覆盖栈 canary/返回地址。

## 2. 触发原理

反汇编（A 层）：

```
5439a: lea  0x45410(%rip),%rdi
543c9: call strchr@plt
543ea: call strchr@plt          ; 定位逗号
54408: call strcpy@plt          ; 拷贝 host 段，无长度限制
54415: call strchr@plt
```

`ParsePasvReply` 解析 `227 Entering Passive Mode (h1,h2,h3,h4,p1,p2)` 形式的响应，把 `h1`（或整段 host）拷贝到局部缓冲区。缓冲区只有 32 字节（反汇编中栈帧布局可确认），`strcpy` 不限制长度。

攻击条件：评测器连接**不可信 FTP 服务器**（题包分发/成绩上传场景），服务器返回超长 host 段。

## 3. 触发过程

1. 配置 Arbiter 使用 FTP 上传/下载。
2. 攻击者控制 FTP 服务器（或中间人），在客户端发起 PASV 后返回：
   `227 Entering Passive Mode (AAAA...(超长),1,2)`
3. `ParsePasvReply` 把超长 host 段 `strcpy` 进 32 字节栈缓冲。
4. 覆盖栈 canary / 保存的返回地址，触发 `__stack_chk_fail` 崩溃，或在无 canary 的构建下控制执行流。

## 4. 影响

评测器进程被远程/近程控制（取决于能否绕过 canary 与 ASLR，Full RELRO 提高了门槛，但崩溃 DoS 已确定）。

## 5. PoC

- 环境相关，未提供独立 PoC：需要先让 Arbiter 连接可控 FTP 服务器。
- 复现要点：用任意 FTP 服务端脚本在 PASV 响应中返回超长 host 段即可。

## 6. 修复建议

1. 用 `snprintf`/`strlcpy` 限制拷贝长度，或先校验逗号数量与每段长度。
2. 解析后校验 `h1..h4` 范围 0–255、端口 1–65535。
3. 对 FTP 响应做长度上限（如 1 KB）。

## 7. 参考

- 反汇编：`evidence/disasm_ParsePasvReply.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
