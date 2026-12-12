#!/bin/bash
# 编译全部 PoC（选手程序，普通 C++，评测机会用 g++ 编译）
set -e
cd "$(dirname "$0")/../poc"
mkdir -p build
for f in *.cpp; do g++ -O2 -o "build/${f%.cpp}" "$f" && echo "built $f"; done
echo "完成，产物在 poc/build/"
