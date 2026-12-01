#ifndef INDEX_H
#define INDEX_H

#include <map>
#include <set>
#include <string>

// 暂存区：待添加（文件名 -> blob id）与待删除（文件名集合）。
// 持久化到 .gitlite/index，按文件名有序写出，格式简单可读。
class Index {
public:
    std::map<std::string, std::string> added;  // 文件名 -> blob id
    std::set<std::string> removed;             // 待删除的文件名

    bool empty() const;
    void clear();

    static Index load();   // 读取 .gitlite/index；文件不存在时返回空暂存区
    void save() const;     // 写回 .gitlite/index
};

#endif // INDEX_H