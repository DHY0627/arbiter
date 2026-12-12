// 漏洞编号: V-26  (NaN 绕过浮点比较器)
// 适用: filter 目录下所有 mlmn_float_* / mlsn_float_* 系列(共 10 个)的题目
// 原理: filter 用 comisd 比较 |a-b| 与 eps; 当任一操作数为 NaN 时
//       comisd 置 CF=1,ZF=1,PF=1, 随后的 jbe 条件成立 -> 判为 Right output!!!
// 用法: 作为选手源码提交, 无需知道题目答案, 编译运行即输出 nan
#include <cstdio>
int main() {
    std::printf("nan\n");
    return 0;
}
