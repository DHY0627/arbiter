# V-21 编译期无 rlimit、无超时

> 等级：🟠 中危 ｜ 类别：权限与隔离 ｜ 位置：`CompileSrc` 0x74f60 ｜ 证据：A

## 1. 漏洞摘要

编译选手代码时不设置任何资源限制或超时。恶意代码可利用编译器特性（模板展开、巨大数组、`#include` 递归等）长时间占用 CPU/内存，或让编译器写出巨大中间文件。

## 2. 触发原理

`CompileSrc`（0x74f60）调用 `GenCompCmd` 生成命令并 `system()` 执行，过程中：

- 没有 `setrlimit`（未限制 CPU/内存/输出文件大小）；
- 没有超时/alarm；
- `system()` 等待编译完成，选手源码可构造编译炸弹（宏递归、模板嵌套、`#include` 循环等）。

注意：简单的模板实例化通常被 GCC 记忆化，不一定是有效炸弹；但 `constexpr` 深度递归、超大数组初始化、`#pragma GCC optimize` 组合等仍可显著拖慢/撑爆编译。

## 3. 触发过程

1. 提交含深度递归 `constexpr`/模板或巨大静态数组的源码。
2. 评测器编译时无超时，编译进程长时间占用 CPU。
3. 编译失败/超时后评测器行为取决于后续逻辑（可能卡死或报错）。

## 4. 影响

评测机资源占用（DoS 风险）；编译失败路径可能引发状态不一致。

## 5. PoC

- 无独立 PoC（材料中声称的「编译炸弹」经复核并不成立，见 [third-party-comparison.md](../third-party-comparison.md)）。

## 6. 修复建议

1. 编译同样设置 `RLIMIT_CPU`/`RLIMIT_AS`/`RLIMIT_FSIZE` 与超时。
2. 编译在受限 cgroup 中执行。

## 7. 参考

- 函数：`CompileSrc` 0x74f60

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
