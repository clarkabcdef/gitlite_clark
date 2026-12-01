#include "../include/Refs.h"
#include "../include/ObjectStore.h"
#include "../include/Repository.h"
#include "../include/Utils.h"

#include <cctype>

std::string Refs::resolve(const std::string& revision) {
    // 与标签名完全相同：优先按标签解析
    if (Repository::tagExists(revision)) {
        return Repository::tagCommit(revision);
    }
    // 否则按提交 id 前缀匹配，多个匹配取字典序最小者
    ObjectStore store;
    std::string best;
    for (const auto& id : store.listIds()) {
        if (id.size() < revision.size()
                || id.compare(0, revision.size(), revision) != 0) {
            continue;
        }
        if (!isCommitObject(id)) {
            continue;
        }
        if (best.empty() || id < best) {
            best = id;
        }
    }
    return best;
}

bool Refs::isCommitObject(const std::string& id) {
    ObjectStore store;
    std::string text = store.get(id);
    static const std::string head = "tree ";
    if (text.compare(0, head.size(), head) != 0) {
        return false;
    }
    return text.size() > head.size()
            && std::isdigit(static_cast<unsigned char>(text[head.size()])) != 0;
}