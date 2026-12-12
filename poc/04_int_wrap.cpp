// 漏洞编号: V-29  (整数读入无范围校验, 低 32 位截断等价)
// 适用: mlmn_int_e / mlmn_int_* 系列
// 原理: filter 用 %d 读入, 内部经 strtol 后按 32 位截断,
//       ans + k*2^32 与 ans 判等
// 用法: 下面演示答案为 3 时输出 3 + 2^32 = 4294967299
#include <cstdio>
int main() {
    std::printf("4294967299\n");
    return 0;
}
