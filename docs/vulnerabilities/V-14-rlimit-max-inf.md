# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# V-14 内存限制可被选手解除（rlim_max = RLIM_INFINITY）

> 等级：🔴 高危 ｜ 类别：权限与隔离 ｜ 位置：`runUnderCtrl` 0x74ccd / 0x74cff ｜ 证据：A

## 1. 漏洞摘要

评测器对选手进程设置 RLIMIT_AS 时把硬限制设为 RLIM_INFINITY，选手程序只需 `setrlimit(RLIMIT_AS, {INF, INF})` 即可解除内存限制，内存超限类题目失去意义。

## 2. 触发原理

反汇编（A 层）：

```
74c96: getrlimit(RLIMIT_AS, &rl)
74cac: shl   $0x14,%rbx          ; rlim_cur = memlimit << 20
74ccd: movq  $-1,0x28(%rsp)      ; rlim_max = RLIM_INFINITY ← 致命
74cff: setrlimit(RLIMIT_AS, &rl)
```

`rlim_max` 设为 `RLIM_INFINITY` 意味着**非特权进程也能把软限制（及硬限制）重新调大**——`setrlimit` 允许在不提高硬限制的前提下提高软限制，而这里硬限制本来就是无限。

选手程序：

```c
struct rlimit rl = { RLIM_INFINITY, RLIM_INFINITY };
setrlimit(RLIMIT_AS, &rl);   // 解除内存限制
```

之后即使故意申请数 GB 内存也不会被 OOM 杀手立即击杀（只受物理内存制约），在评测机上制造 DoS 或让「内存超限」题失效。

## 3. 触发过程

1. 评测器运行选手程序前设置 `RLIMIT_AS`，硬限制 `RLIM_INFINITY`。
2. 选手程序进入后调用 `setrlimit(RLIMIT_AS, {INF, INF})` 调大限制。
3. 分配大量内存（例如 `mmap` 数 GB 并触碰），评测机物理内存被耗尽。
4. 评测器的 `wait4`/超时机制可能无法及时回收，影响同机其他评测。

## 4. 影响

内存超限类题目失效；评测机 DoS。

## 5. PoC

- `poc/10_mem_unlimit.cpp`：`setrlimit(RLIMIT_AS, {INF, INF})` 并打印前后限制值对比。
  运行前提：在评测器环境（或任意 shell 里先 `ulimit -v` 模拟）。

## 6. 修复建议

1. `rlim_max` 设为与 `rlim_cur` 相同的值（或至少非无限），使选手无法上调。
2. 同时设置 `RLIMIT_DATA`/`RLIMIT_STACK`，并用 cgroup v2 `memory.max` 做真限制。
3. 降权后由 supervisor 统一设置，选手无法修改自身 rlimit（同 uid 下 `setrlimit` 仍受硬限制约束，但硬限制本身要收紧）。

## 7. 参考

- 反汇编：`evidence/disasm_runUnderCtrl_part1.txt`、`part2.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
