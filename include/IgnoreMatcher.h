#ifndef IGNOREMATCHER_H
#define IGNOREMATCHER_H

#include <string>
#include <vector>

// .gitliteignore 解释器。
// 每条规则只与工作目录根目录的完整文件名匹配（不递归子目录）；
// 支持 *、?、反斜杠转义、行首 ! 反选、行首 / 锚定；
// 多条规则匹配同一文件时，以最后一条匹配规则为准。
class IgnoreMatcher {
public:
    IgnoreMatcher();  // 读取当前工作目录的 .gitliteignore（不存在则无规则）

    bool isIgnored(const std::string& name) const;

private:
    struct Rule {
        bool negate;            // true 表示 ! 反选
        std::string pattern;    // 已去掉行首 '/'，保留反斜杠转义
    };
    std::vector<Rule> rules;

    static bool matchGlob(const std::string& pattern, const std::string& name);
};

#endif // IGNOREMATCHER_H