#include "../include/Repository.h"
#include "../include/Utils.h"

#include <cstdio>

std::string Repository::getGitliteDir() {
    return ".gitlite";
}

std::string Repository::path(const std::string& sub) {
    return Utils::join(getGitliteDir(), sub);
}

std::string Repository::indexPath() {
    return path("index");
}

std::string Repository::headPath() {
    return path("HEAD");
}

std::string Repository::objectPath(const std::string& id) {
    return Utils::join(path("objects"),
                       Utils::join(id.substr(0, 2), id.substr(2)));
}

std::string Repository::headsDirPath() {
    return path("refs/heads");
}

std::string Repository::tagsDirPath() {
    return path("refs/tags");
}

std::string Repository::branchRefPath(const std::string& branch) {
    return Utils::join(headsDirPath(), branch);
}

std::string Repository::tagRefPath(const std::string& tag) {
    return Utils::join(tagsDirPath(), tag);
}

bool Repository::initialized() {
    return Utils::isDirectory(getGitliteDir());
}

void Repository::createLayout() {
    Utils::createDirectories(path("objects"));
    Utils::createDirectories(path("refs/heads"));
    Utils::createDirectories(path("refs/tags"));
}

std::string Repository::readRef(const std::string& refPath) {
    std::string content = Utils::readContentsAsString(refPath);
    while (!content.empty() && (content.back() == '\n' || content.back() == '\r')) {
        content.pop_back();
    }
    return content;
}

void Repository::writeRef(const std::string& refPath, const std::string& commitId) {
    Utils::writeContents(refPath, commitId + "\n");
}

std::string Repository::readHeadRef() {
    std::string content = readRef(headPath());  // "ref: refs/heads/master"
    const std::string prefix = "ref: ";
    if (content.compare(0, prefix.size(), prefix) == 0) {
        return content.substr(prefix.size());
    }
    return content;
}

std::string Repository::currentBranch() {
    std::string ref = readHeadRef();
    size_t pos = ref.find_last_of('/');
    return (pos == std::string::npos) ? ref : ref.substr(pos + 1);
}

std::string Repository::headCommit() {
    return readRef(path(readHeadRef()));
}

void Repository::writeHead(const std::string& ref) {
    Utils::writeContents(headPath(), "ref: " + ref + "\n");
}

std::string Repository::branchCommit(const std::string& branch) {
    return readRef(branchRefPath(branch));
}

void Repository::writeBranchCommit(const std::string& branch, const std::string& id) {
    writeRef(branchRefPath(branch), id);
}

void Repository::removeBranch(const std::string& branch) {
    std::remove(branchRefPath(branch).c_str());
}

bool Repository::branchExists(const std::string& branch) {
    return Utils::isFile(branchRefPath(branch));
}

std::vector<std::string> Repository::listBranches() {
    return Utils::plainFilenamesIn(headsDirPath());
}

bool Repository::tagExists(const std::string& tag) {
    return Utils::isFile(tagRefPath(tag));
}

std::string Repository::tagCommit(const std::string& tag) {
    return readRef(tagRefPath(tag));
}

void Repository::writeTagCommit(const std::string& tag, const std::string& id) {
    writeRef(tagRefPath(tag), id);
}

std::vector<std::string> Repository::listTags() {
    return Utils::plainFilenamesIn(tagsDirPath());
}