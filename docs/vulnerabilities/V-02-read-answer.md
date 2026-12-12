# V-02 标准答案与选手同 uid 可读

> 等级：🔴 高危 ｜ 类别：权限与隔离 ｜ 位置：`evaldata/*.ans`（模板 0x99d84） ｜ 证据：A+B

## 1. 漏洞摘要

标准答案文件 `evaldata/<task><i>.ans` 直接以路径形式传给 filter，从不拷贝隔离，权限默认 0640（属于运行用户）。由于降权失败（V-01），选手程序与评测器同 uid，可以直接读取全部标准答案。

## 2. 触发原理

`sampletest` 只对**输入文件**做拷贝和权限收紧：

```
7542b/75433: cp -f <题包>/<task><i>.in ./<task>.in   ; 拷入工作目录
754b6/754e4: chmod 444 ./<task>.in                    ; 输入只读
7550c:       sprintf("%s/%s/%s%d.ans", ..., ans)      ; 构造答案路径
7551e:       access(ans, F_OK)                        ; 只检查存在性
7555d:       runUnderCtrl(...)                         ; 运行选手
755c1:       sprintf("./%s %s.in %s.out %s", ..., ans); filter 命令带答案路径
```

答案路径（`.rodata` 0x99d84 `%s/evaldata/%s%d.ans`）自始至终是**明文路径**，filter 以当前进程身份打开它。评测器既不把它拷贝到隔离位置，也不在运行选手前收紧其权限。V-01 又让选手与评测器同 uid，因此：

- 选手程序知道题目名与测试点序号后，可直接 `fopen("evaldata/<task>1.ans")` 读取答案；
- 甚至不需要知道路径：可以从工作目录向上逐级搜索 `evaldata/`，用 `.in` 内容匹配对应测试点（见 PoC 05 的自动认题逻辑）。

## 3. 触发过程

1. 评测器加载题目，工作目录出现 `./<task>.in`（评测器每个样例拷入）。
2. 选手程序读取 `./<task>.in` 得到当前输入内容。
3. 程序向上遍历父目录，找到 `evaldata/` 目录。
4. 在 `evaldata/` 中枚举 `*.in`，内容与当前 `./<task>.in` 相同者对应的 `.ans` 即标准答案。
5. 读取该 `.ans` 内容并写到自己程序的 stdout（即评测用的 `.out`），满分。

## 4. 影响

选手无需实现任何算法即可在所有测试点拿满分；这是本地评测场景下最直接的作弊路径。

## 5. PoC

- `poc/05_read_ans.cpp`：读取当前 `.in`，向上查找 `evaldata/`，按内容匹配后原样输出对应 `.ans`。
  运行前提：真实评测目录（工作目录含 `<task>.in`、上级有 `evaldata/`），且缺少 V-01 修复。

## 6. 修复建议

1. 把标准答案移出选手可达路径：评测时由特权侧读取后通过管道/临时 fd 传给 filter，而不是传文件路径。
2. 即使保留文件路径，也应在 `runUnderCtrl` 前 `chmod 000` 或 `chown` 到评测器之外的用户，并在评测后恢复。
3. 配合 V-01 修复（真正降权）才能从根上解决。

## 7. 参考

- 反汇编：`evidence/filter_matrix.txt`（filter 参数形态）、`evidence/disasm_runUnderCtrl_part2.txt`

---

[← 返回 README](../../README.md) ｜ [← 项目总览](../00-overview.md) ｜ [全部漏洞](.)
