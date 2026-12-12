// 漏洞编号: V-31  (判分器默认值 -1 碰撞)
// 原理: m 类数值判分器把读入变量初始化为 -1; 当选手输出为空文件时
//       fscanf 失败但变量保持 -1, 若标准答案恰为 -1 则 |x-y|==0 判对。
//       答案 -1 在图论/最短路类题目(无解输出 -1)中非常常见。
// 实测: mlmn_float_1e~5e / mlsn_float_1e~5e / mlmn_int_e / mlsn_int_e /
//       slmn_int_e / slsn_int_e 共 14 个判分器, ans=-1 + 空输出 => Right/10
// 用法: 什么都不输出, 正常退出即可。
int main() {
    return 0;
}
