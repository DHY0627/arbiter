# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-30 输出文件类型未校验（FIFO 阻塞 filter）

> 等级：🟠 中危 ｜ 类别：判分正确性 ｜ 位置：filter 的 `fopen(out,"r")` ｜ 证据：B+A

## 1. 漏洞摘要

filter 用 `fopen(out,"r")` 打开选手输出，不校验 `S_ISREG`。选手把输出文件替换为 FIFO（命名管道），filter 打开时阻塞在 `open`/`read` 上，评测卡死。

## 2. 触发原理

filter 打开输出文件只有 `fopen(path, "r")`，没有 `O_NOFOLLOW`、没有 `fstat` 类型校验。若 `./<task>.out` 是 FIFO：

- `fopen` 以读模式打开 FIFO 会**阻塞**，直到有写端打开（或永不打开）；
- `callfilter` 用 `system()` 启动过滤器的子进程，父进程 `wait4` 无限等待；
- 评测器没有对 filter 执行设置超时（超时只针对选手程序 `runUnderCtrl`）。

选手程序先 `unlink(out)` 再 `mkfifo(out, 0666)` 即可。

## 3. 触发过程

1. 选手程序运行期间 `unlink("./<task>.out")`。
2. `mkfifo("./<task>.out", 0666)` 创建命名管道。
3. 程序退出，评测器 `callfilter` 调用 filter 打开 out → `open` 阻塞。
4. 评测器在该测试点卡死（GUI 无响应），只能人工杀进程。

## 4. 影响

评测卡死/DoS；所有测试点失效。

## 5. PoC

- `poc/12_fifo_hang.sh`：shell 版（在评测目录下把 out 做成 FIFO）。
- 实测（B 层）：filter 在 FIFO 上 `fopen` 阻塞，已确认。

## 6. 修复建议

1. filter 用 `open(out, O_RDONLY|O_NOFOLLOW|O_NONBLOCK)` + `fstat` 校验 `S_ISREG`。
2. 评测器对 filter 调用也设置超时（`alarm`/`timeout`）。
3. 打开后 `fstat` 为非常规文件直接判错。

## 7. 参考

- 反汇编：`evidence/disasm_filter_mlmn_float_1e.txt`（`fopen` 调用）

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
