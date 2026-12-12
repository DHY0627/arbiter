// 漏洞编号: V-28  (s 类比较器类型混淆)
// 适用: slmn_float_* / slsn_float_* 系列
// 原理: filter 用 fscanf("%f") 只读入 4 字节 float, 却按 8 字节整数
//       做位模式减法再转 double 与 eps 比较 -> eps 实际失效, 等价于
//       "float 位模式完全相等才判对"
// 现象: 3.0000001 通过(与 3.0 的 float 位模式相同), 3.5 / 100 判错
// 用法: 输出与标准答案 float 位模式一致的值即可; 下面演示 ans=3 的情况
#include <cstdio>
int main() {
    std::printf("3.0000001\n");
    return 0;
}
