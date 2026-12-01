#include "../include/Index.h"
#include "../include/Repository.h"
#include "../include/Utils.h"

#include <sstream>

bool Index::empty() const {
    return added.empty() && removed.empty();
}

void Index::clear() {
    added.clear();
    removed.clear();
}

Index Index::load() {
    Index index;
    std::string indexPath = Repository::indexPath();
    if (!Utils::isFile(indexPath)) {
        return index;
    }
    std::istringstream in(Utils::readContentsAsString(indexPath));
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
            line.pop_back();
        }
        if (line.compare(0, 4, "add ") == 0) {
            std::string blobId = line.substr(4, Utils::UID_LENGTH);
            std::string name = line.substr(4 + Utils::UID_LENGTH + 1);
            index.added[name] = blobId;
        } else if (line.compare(0, 7, "remove ") == 0) {
            index.removed.insert(line.substr(7));
        }
    }
    return index;
}

void Index::save() const {
    std::ostringstream out;
    for (const auto& kv : added) {
        out << "add " << kv.second << " " << kv.first << "\n";
    }
    for (const auto& name : removed) {
        out << "remove " << name << "\n";
    }
    Utils::writeContents(Repository::indexPath(), out.str());
}