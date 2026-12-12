#!/bin/sh
# 漏洞编号: V-30  (filter 用 fopen(out,"r") 打开选手输出, 不校验文件类型)
# 原理: filter 对输出文件直接 fopen, 若是 FIFO 会永久阻塞; callfilter 的
#       system() 同步等待 -> 评测线程卡死, 整场评测挂起。
# 用法: 在评测工作目录执行; 本脚本会把该题目输出文件替换成 FIFO。
#       更直接的做法是在选手程序里 mkfifo(同名的 .out 文件) 后退出。
set -e
# 找出工作目录里的题目标识(形如 <task>.in), 推导输出文件名
for f in ./*.in; do
    [ -e "$f" ] || continue
    out="${f%.in}.out"
    rm -f "$out"
    mkfifo "$out"
    echo "[poc] created FIFO: $out  (filter 将在此永久阻塞)"
done
