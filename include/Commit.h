#ifndef COMMIT_H
#define COMMIT_H

#include <map>
#include <string>
#include <vector>

// 建议类：抽象一次提交（消息、时间戳、父提交、文件快照），可自由设计或删除。
// tag 是指向提交的仓库引用，不属于 Commit 对象自身。

// 一次提交的完整快照：文件表（文件名 -> blob id）、父提交、时间戳与消息。
// 序列化格式是确定性的：相同内容必须产生相同的文本，从而产生相同的 id。
class Commit {
public:
    std::vector<std::string> parents;  // 父提交 id（0 个或 2 个见 merge）
    long long timestamp = 0;  // 保存的 Unix 时间戳
    std::string message;  //原文
    std::map<std::string, std::string> files;  // 文件名 -> blob id

    // 提交对象的文本形式，如：
    //  tree 2
    //  <blob> f.txt
    //  <blob> g.txt
    //  parent <id>
    //  1234567890
    //
    //  commit message
    std::string serialize() const;  //序列化（）
    static Commit parse(const std::string& text);

    std::string id() const;                    // sha1(serialize())
    std::string store() const;                 // 写入对象库并返回 id
    static Commit load(const std::string& commitId);  // 从对象库读取

    // log / global-log 的单条提交输出格式：
    //   ===
    //   commit <id>
    //   Merge: <p0 前7位> <p1 前7位>    （仅合并提交）
    //   Date: <EEE MMM dd HH:mm:ss yyyy Z>
    //   <message>
    //   （空行）
    std::string formatEntry() const;

    // 把 Unix 时间戳按本地时区格式化为 "EEE MMM dd HH:mm:ss yyyy Z"。
    static std::string formatDate(long long timestamp);
};

#endif // COMMIT_H

