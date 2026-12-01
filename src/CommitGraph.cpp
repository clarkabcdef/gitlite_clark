#include "../include/CommitGraph.h"
#include "../include/Commit.h"
#include "../include/Repository.h"

#include <algorithm>
#include <set>

std::vector<std::string> CommitGraph::reachableCommits() {
    std::vector<std::string> work;
    for (const auto& branch : Repository::listBranches()) {
        work.push_back(Repository::branchCommit(branch));
    }
    for (const auto& tag : Repository::listTags()) {
        work.push_back(Repository::tagCommit(tag));
    }

    std::set<std::string> seen;
    std::vector<std::pair<long long, std::string>> commits;
    while (!work.empty()) {
        std::string id = work.back();
        work.pop_back();
        if (id.empty() || !seen.insert(id).second) {
            continue;  // 已被访问过（多引用可达时去重）
        }
        Commit commit = Commit::load(id);
        commits.emplace_back(commit.timestamp, id);
        for (const auto& parent : commit.parents) {
            work.push_back(parent);
        }
    }

    // 提交时间从新到旧；时间相同时按完整 id 字典序从小到大
    std::sort(commits.begin(), commits.end(),
              [](const std::pair<long long, std::string>& a,
                 const std::pair<long long, std::string>& b) {
                  if (a.first != b.first) {
                      return a.first > b.first;
                  }
                  return a.second < b.second;
              });

    std::vector<std::string> result;
    result.reserve(commits.size());
    for (const auto& entry : commits) {
        result.push_back(entry.second);
    }
    return result;
}

std::set<std::string> CommitGraph::ancestorSet(const std::string& commitId) {
    std::set<std::string> ancestors;
    std::vector<std::string> work{commitId};
    while (!work.empty()) {
        std::string id = work.back();
        work.pop_back();
        if (id.empty() || !ancestors.insert(id).second) {
            continue;
        }
        Commit commit = Commit::load(id);
        for (const auto& parent : commit.parents) {
            work.push_back(parent);
        }
    }
    return ancestors;
}

std::string CommitGraph::mergeBase(const std::string& commitA, const std::string& commitB) {
    std::set<std::string> ancestorsA = ancestorSet(commitA);
    std::vector<std::string> queue{commitB};
    std::set<std::string> visited;
    size_t head = 0;
    while (head < queue.size()) {  // 广度优先
        std::string id = queue[head++];
        if (!visited.insert(id).second) {
            continue;
        }
        if (ancestorsA.count(id)) {
            return id;
        }
        Commit commit = Commit::load(id);
        for (const auto& parent : commit.parents) {
            queue.push_back(parent);
        }
    }
    return "";
}