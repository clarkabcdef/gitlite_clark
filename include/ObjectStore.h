#ifndef OBJECTSTORE_H
#define OBJECTSTORE_H

#include <string>
#include <vector>

// 对象库：blob（文件内容）与 commit（提交文本）统一按内容 SHA-1 存放。
// 同一内容只存一份；读取时按 id 直接取回原始字节。
class ObjectStore {
public:
    // 存入内容，返回其 40 位 id；已存在则不重复写入。
    std::string put(const std::string& content);

    // 按 id 取回内容。调用方应保证 id 对应的对象存在。
    std::string get(const std::string& id) const;

    bool contains(const std::string& id) const;

    // 枚举对象库中所有对象的 id（字典序）。
    std::vector<std::string> listIds() const;
};

#endif // OBJECTSTORE_H