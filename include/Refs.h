#ifndef REFS_H
#define REFS_H

#include <string>

// 引用解析器：把 revision 的各种形式统一解析成提交 id。
// revision 可以是标签名、完整提交 id、任意长度的提交 id 前缀；
// 与标签名完全相同时优先按标签解析，否则按提交 id 前缀匹配
// （多个匹配时取 id 字典序最小者）。无法解析时返回空串。
class Refs {
public:
    static std::string resolve(const std::string& revision);

private:
    // 判断某个对象 id 是否为提交对象（靠内容头 "tree " 识别）。
    static bool isCommitObject(const std::string& id);
};

#endif // REFS_H