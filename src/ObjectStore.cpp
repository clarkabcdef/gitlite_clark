#include "../include/ObjectStore.h"
#include "../include/Repository.h"
#include "../include/Utils.h"

#include <algorithm>
#include <dirent.h>

std::string ObjectStore::put(const std::string& content) {
    std::string id = Utils::sha1(content);
    std::string filePath = Repository::objectPath(id);
    if (!Utils::exists(filePath)) {
        Utils::writeContents(filePath, content);
    }
    return id;
}

std::string ObjectStore::get(const std::string& id) const {
    return Utils::readContentsAsString(Repository::objectPath(id));
}

bool ObjectStore::contains(const std::string& id) const {
    return Utils::isFile(Repository::objectPath(id));
}

std::vector<std::string> ObjectStore::listIds() const {
    std::vector<std::string> ids;
    std::string objectsDir = Repository::path("objects");
    DIR* dir = opendir(objectsDir.c_str());
    if (dir == nullptr) {
        return ids;
    }
    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        std::string sub = entry->d_name;
        if (sub.size() != 2 || sub.find('.') != std::string::npos) {
            continue;
        }
        std::string subDir = Utils::join(objectsDir, sub);
        for (const auto& name : Utils::plainFilenamesIn(subDir)) {
            ids.push_back(sub + name);
        }
    }
    closedir(dir);
    std::sort(ids.begin(), ids.end());
    return ids;
}