# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-04 filter 可被选手替换

> 等级：🔴 高危 ｜ 类别：文件系统 ｜ 位置：`TaskTest` 0x75a95 `cp -f %s/%s/%s %s` + `callfilter` 0x7519c `system()` ｜ 证据：A

## 1. 漏洞摘要

评测开始前，`TaskTest` 用 `system("cp -f ...")` 把判分器复制到工作目录，之后 `sampletest` 用 `system("./<plug> ...")` 执行它。拷贝只发生一次且工作目录对选手可写。选手程序在运行期间用同名脚本覆盖该 filter，后续样例就由攻击脚本判分。

## 2. 触发原理

相关代码（A 层）：

```
TaskTest 0x75a95  sprintf("cp -f %s/%s/%s %s", ..., plug)   ; 拷贝 filter
         0x75a9f  system(...)                               ; 仅评测开始时一次

sampletest 0x755c1 sprintf("./%s %s.in %s.out %s", plug, ...)
           0x755cb callfilter(0x75140)
                  0x75171 open("/tmp/_eval.score", O_RDWR|O_CREAT|O_TRUNC, 0600)
                  0x7519c system(cmd)                        ; 执行 ./<plug>
```

攻击要点：

- filter 被拷贝到**工作目录**（与选手程序同一可写目录），而 `system()` 执行的是 `./<plug>`（相对路径）。
- 选手程序的运行时间早于 filter 的执行（先 `runUnderCtrl`，后 `callfilter`），覆盖恰好发生在 filter 被调用之前。
- 伪造 filter 只需向 stdout 打印两行：消息行 + 分数行。因为 `callfilter` 把 stdout `dup2` 到 `/tmp/_eval.score`，`readscorefile` 先 `getdelim` 读消息行、再 `fscanf("%d")` 读分数。

注意：只打印单行 `100` 是**无效**的——分数读取用两个阶段，缺消息行会导致 `fscanf` 读到消息行而失败，分数为 0。

## 3. 触发过程

1. 评测开始，`TaskTest` 把 filter 拷入工作目录（如 `./mlmn_float_1e`）。
2. 选手程序运行，遍历工作目录，找出可执行文件（filter 副本）。
3. 用同名 shell 脚本覆盖它们：
   ```sh
   #!/bin/sh
   echo 'Right output!!!'
   echo 10
   ```
4. 选手程序退出，`sampletest` 调用 `./<plug> ...` 执行被覆盖的脚本。
5. 脚本输出被重定向到 `/tmp/_eval.score`，`readscorefile` 读到 `Right output!!!` + `10`，该样例满分。
6. 对后续所有样例重复生效（filter 副本一直存在，除非每样例重新拷贝）。

## 4. 影响

选手无需解题即可让任意测试点满分，且可针对不同测试点伪造不同分数。

## 5. PoC

- `poc/07_replace_filter.cpp`：运行期扫描工作目录，把可执行文件（filter 副本）覆盖为满分脚本。
  运行前提：工作目录可写、选手与评测器同 uid（V-01）。

## 6. 修复建议

1. filter 应使用**绝对路径**（如 `/opt/arbiter/filters/<plug>`）执行，而不是工作目录下的相对路径。
2. 拷贝到工作目录的 filter 立即 `chmod 0555` 且 `chown` 到不可写用户；或干脆不拷贝。
3. 调用前校验 filter 的哈希/大小。
4. 执行方式改为 `fork + execve`，避免 shell 解释。

## 7. 参考

- 反汇编：`evidence/disasm_callfilter.txt`；字符串 `cp -f %s/%s/%s %s`（0x99e0f）、`./%s %s.in %s.out %s`（0x99df9）

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
