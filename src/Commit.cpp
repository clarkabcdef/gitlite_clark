#include "../include/Commit.h"
#include "../include/ObjectStore.h"
#include "../include/Utils.h"

#include <ctime>
#include <sstream>
// 建议类 Commit 的实现文件，可按需使用或删除。

std::string Commit::serialize() const {
    std::ostringstream out;
    out << "tree " << files.size() << "\n";
    for (const auto& kv : files) {  // std::map 按文件名有序，保证唯一性
        out << kv.second << " " << kv.first << "\n";
    }
    for (const auto& parent : parents) {
        out << "parent " << parent << "\n";
    }
    out << timestamp << "\n";
    out << "\n";
    out << message;
    return out.str();
}

Commit Commit::parse(const std::string& text) {
    Commit commit;
    std::istringstream in(text);
    std::string line;

    std::getline(in, line);  // "tree N"
    size_t count = std::stoul(line.substr(5));
    for (size_t i = 0; i < count; ++i) {
        std::getline(in, line);
        std::string blobId = line.substr(0, Utils::UID_LENGTH);
        std::string name = line.substr(Utils::UID_LENGTH + 1);
        commit.files[name] = blobId;
    }
    while (std::getline(in, line) && line.compare(0, 7, "parent ") == 0) {
        commit.parents.push_back(line.substr(7));
    }
    commit.timestamp = std::stoll(line);
    std::getline(in, line);  // 空行
    std::ostringstream rest;
    rest << in.rdbuf();
    commit.message = rest.str();
    return commit;
}

std::string Commit::id() const {
    return Utils::sha1(serialize());
}

std::string Commit::store() const {
    std::string text = serialize();
    ObjectStore store;
    return store.put(text);
}

Commit Commit::load(const std::string& commitId) {
    ObjectStore store;
    return parse(store.get(commitId));
}

std::string Commit::formatDate(long long timestamp) {
    std::time_t t = static_cast<std::time_t>(timestamp);
    std::tm tmBuf{};
    localtime_r(&t, &tmBuf);
    char buffer[64];
    std::strftime(buffer, sizeof(buffer), "%a %b %d %H:%M:%S %Y %z", &tmBuf);
    return std::string(buffer);
}

std::string Commit::formatEntry() const {
    std::ostringstream out;
    out << "===\n";
    out << "commit " << id() << "\n";
    if (parents.size() >= 2) {
        out << "Merge: " << parents[0].substr(0, 7) << " "
            << parents[1].substr(0, 7) << "\n";
    }
    out << "Date: " << formatDate(timestamp) << "\n";
    out << message << "\n";
    out << "\n";
    return out.str();
}