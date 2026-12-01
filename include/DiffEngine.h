#ifndef DIFFENGINE_H
#define DIFFENGINE_H

#include <string>

// diff / show 的差异计算与输出（Bonus-2 使用）：
// 按行 LCS 生成编辑序列，输出 unified 格式（hunk 头、上下文、\ No newline 等）。
class DiffEngine {
public:
    // 以 path 为文件名输出 old/new 两个版本的差异（a/path 与 b/path）。
    // exists 为 false 的一侧视为不存在，文件头写 /dev/null。
    // 两侧存在性一致且内容完全相同时不输出任何内容。
    static void printDiff(const std::string& path,
                          const std::string& oldContent, bool oldExists,
                          const std::string& newContent, bool newExists);
};

#endif // DIFFENGINE_H