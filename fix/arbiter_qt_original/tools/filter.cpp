// 示例 special judge（对应原程序 filter/ 目录下的 fulltext_e）
// 用法: fulltext_e <输入文件> <选手输出> <标准答案>
// 结果写入 /tmp/_eval.score（与 arbiter 的约定一致）
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <vector>

static std::vector<long long> readInts(const char* path)
{
    std::vector<long long> v;
    FILE* f = fopen(path, "r");
    if (!f) return v;
    long long x;
    while (fscanf(f, "%lld", &x) == 1) v.push_back(x);
    fclose(f);
    return v;
}

int main(int argc, char** argv)
{
    if (argc < 4) {
        fprintf(stderr, "usage: %s <in> <out> <ans>\n", argv[0]);
        return 2;
    }

    std::vector<long long> out = readInts(argv[2]);
    std::vector<long long> ans = readInts(argv[3]);

    int score = 0;
    if (out.empty()) {
        score = 0;
    } else if (out == ans) {
        score = 100;
    } else {
        // 按正确 token 比例给分
        int n = (int)ans.size(), same = 0;
        for (int i = 0; i < n && i < (int)out.size(); ++i)
            if (out[i] == ans[i]) ++same;
        score = n ? same * 100 / n : 0;
    }

    FILE* f = fopen("/tmp/_eval.score", "w");
    if (!f) {
        fprintf(stderr, "Can not open eval record file!\n");
        return 1;
    }
    fprintf(f, "%d\n", score);
    fclose(f);
    return 0;
}
