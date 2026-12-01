#include "../include/DiffEngine.h"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

namespace {

// 一行内容：text 不含 '\n'，但保留行内的 '\r'；
// hasNewline 表示该行是否以 '\n' 结尾。
struct Line {
    std::string text;
    bool hasNewline;
};

// 只按 '\n' 切分；末尾没有 '\n' 的那一段 hasNewline 为 false。
std::vector<Line> splitLines(const std::string& content) {
    std::vector<Line> lines;
    size_t start = 0;
    while (start < content.size()) {
        size_t pos = content.find('\n', start);
        if (pos == std::string::npos) {
            lines.push_back({content.substr(start), false});
            break;
        }
        lines.push_back({content.substr(start, pos - start), true});
        start = pos + 1;
    }
    return lines;
}

// 两行相同：文本相同，且末尾是否换行也相同。
bool sameLine(const Line& a, const Line& b) {
    return a.text == b.text && a.hasNewline == b.hasNewline;
}

// 编辑操作：0 = Equal，1 = Delete，2 = Insert，携带行内容。
struct Op {
    int kind;
    Line line;
};

// 按完整行做 LCS 生成编辑序列；删除旧行与添加新行 LCS 等长时优先删除旧行。
std::vector<Op> buildOps(const std::vector<Line>& oldLines,
                         const std::vector<Line>& newLines) {
    int n = (int)oldLines.size();
    int m = (int)newLines.size();

    // dp[i][j] = oldLines[i..] 与 newLines[j..] 的 LCS 长度
    std::vector<std::vector<int>> dp(n + 1, std::vector<int>(m + 1, 0));
    for (int i = n - 1; i >= 0; --i) {
        for (int j = m - 1; j >= 0; --j) {
            if (sameLine(oldLines[i], newLines[j])) {
                dp[i][j] = dp[i + 1][j + 1] + 1;
            } else {
                dp[i][j] = std::max(dp[i + 1][j], dp[i][j + 1]);
            }
        }
    }

    std::vector<Op> ops;
    int i = 0, j = 0;
    while (i < n && j < m) {
        if (sameLine(oldLines[i], newLines[j])) {
            ops.push_back({0, oldLines[i]});
            ++i;
            ++j;
        } else if (dp[i + 1][j] >= dp[i][j + 1]) {
            ops.push_back({1, oldLines[i]});
            ++i;
        } else {
            ops.push_back({2, newLines[j]});
            ++j;
        }
    }
    while (i < n) {
        ops.push_back({1, oldLines[i]});
        ++i;
    }
    while (j < m) {
        ops.push_back({2, newLines[j]});
        ++j;
    }
    return ops;
}

// 输出一条操作行；没有末尾换行的行后面补一行标记。
void printOp(const Op& op) {
    char prefix = (op.kind == 0) ? ' ' : (op.kind == 1 ? '-' : '+');
    std::cout << prefix << op.line.text << '\n';
    if (!op.line.hasNewline) {
        std::cout << "\\ No newline at end of file\n";
    }
}

// 按 3 行上下文输出所有 hunk；相邻变更间隔不超过 6 个未修改行时合并。
void printHunks(const std::vector<Op>& ops) {
    std::vector<int> changes;
    for (int k = 0; k < (int)ops.size(); ++k) {
        if (ops[k].kind != 0) {
            changes.push_back(k);
        }
    }
    if (changes.empty()) {
        return;
    }

    const int context = 3;

    // oldBefore[k] / newBefore[k]：ops[0..k) 在旧 / 新文件中占用的行数
    std::vector<int> oldBefore(ops.size() + 1, 0);
    std::vector<int> newBefore(ops.size() + 1, 0);
    for (int k = 0; k < (int)ops.size(); ++k) {
        oldBefore[k + 1] = oldBefore[k] + (ops[k].kind != 2 ? 1 : 0);
        newBefore[k + 1] = newBefore[k] + (ops[k].kind != 1 ? 1 : 0);
    }

    size_t c = 0;
    while (c < changes.size()) {
        // 找到本 hunk 的最后一个变更
        size_t d = c;
        while (d + 1 < changes.size()
                && changes[d + 1] - changes[d] - 1 <= 2 * context) {
            ++d;
        }

        int start = std::max(0, changes[c] - context);
        int end = std::min((int)ops.size() - 1, changes[d] + context);

        int oldCount = 0;
        int newCount = 0;
        for (int k = start; k <= end; ++k) {
            if (ops[k].kind != 2) ++oldCount;
            if (ops[k].kind != 1) ++newCount;
        }
        int oldStart = (oldCount == 0) ? 0 : oldBefore[start] + 1;
        int newStart = (newCount == 0) ? 0 : newBefore[start] + 1;

        std::cout << "@@ -" << oldStart << ',' << oldCount
                  << " +" << newStart << ',' << newCount << " @@\n";
        for (int k = start; k <= end; ++k) {
            printOp(ops[k]);
        }

        c = d + 1;
    }
}

}  // namespace

void DiffEngine::printDiff(const std::string& path,
                           const std::string& oldContent, bool oldExists,
                           const std::string& newContent, bool newExists) {
    if (oldExists == newExists && oldContent == newContent) {
        return;  // 没有差异
    }

    std::cout << "diff --gitlite a/" << path << " b/" << path << '\n';
    std::cout << "--- " << (oldExists ? "a/" + path : std::string("/dev/null")) << '\n';
    std::cout << "+++ " << (newExists ? "b/" + path : std::string("/dev/null")) << '\n';

    std::vector<Line> oldLines = splitLines(oldContent);
    std::vector<Line> newLines = splitLines(newContent);
    printHunks(buildOps(oldLines, newLines));
}