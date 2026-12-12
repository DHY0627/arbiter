#!/bin/bash
# 复现原版 filter 判分矩阵（在 aarch64 上使用 qemu-x86_64；x86-64 主机可直接运行 filter）
# 前置：已准备 amd64 sysroot（Debian/Ubuntu 的 libc6 amd64 包解压到 /tmp/amd64-sysroot）
set -u
QEMU=${QEMU:-}
SYSROOT=${SYSROOT:-/tmp/amd64-sysroot}
FILTER_DIR=${FILTER_DIR:-$(cd "$(dirname "$0")/../../Arbiter/local/filter" 2>/dev/null && pwd)}
[ -z "$FILTER_DIR" ] && FILTER_DIR=${1:?用法: run_matrix.sh [filter目录]}
WORK=$(mktemp -d); cd "$WORK"
printf '1\n' > t.in

run() { # $1=filter $2=out $3=ans
  printf '%s\n' "$2" > t.out; printf '%s\n' "$3" > t.ans
  rm -f /tmp/_eval.score
  if [ -n "$QEMU" ]; then $QEMU -L "$SYSROOT" "$FILTER_DIR/$1" t.in t.out t.ans >/dev/null 2>&1
  else "$FILTER_DIR/$1" t.in t.out t.ans >/dev/null 2>&1; fi
  msg=$(sed -n 1p /tmp/_eval.score 2>/dev/null); sc=$(sed -n 2p /tmp/_eval.score 2>/dev/null)
  printf '%-18s | out=%-14s | ans=%-4s | %-42s | score=%s\n' "$1" "$2" "$3" "$msg" "$sc"
}

echo "filter             | 输出           | 答案  | 判定消息                                     | 分数"
echo "-----------------------------------------------------------------------------------------------------------"
run mlmn_float_1e 3 3;      run mlmn_float_1e 4 3;   run mlmn_float_1e nan 3
run mlmn_float_1e inf 3;    run mlmn_float_1e 3.09 3; run mlmn_float_1e 3.11 3
run slmn_float_1e 3 3;      run slmn_float_1e nan 3; run slmn_float_1e 3.0000001 3
run mlsn_float_1e nan 3;    run mlmn_float_5e nan 3; run mlmn_float_5e 3.0000001 3
run mlmn_int_e 3 3;         run mlmn_int_e 4294967299 3; run mlmn_int_e 2147483651 3
run fulltext_e 3 3
rm -rf "$WORK"
