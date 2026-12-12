#include "../include/SomeObj.h"

#include "../include/Commit.h"
#include "../include/CommitGraph.h"
#include "../include/DiffEngine.h"
#include "../include/IgnoreMatcher.h"
#include "../include/Index.h"
#include "../include/Merger.h"
#include "../include/ObjectStore.h"
#include "../include/Refs.h"
#include "../include/Repository.h"
#include "../include/Utils.h"

#include <cstdio>
#include <ctime>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

// ---------- 文件与快照的小工具 ----------

// 读取某个 blob 的原始内容。
std::string blobText(const std::string& blobId) {
    ObjectStore store;
    return store.get(blobId);
}

// 工作目录中是否存在该普通文件。
bool workExists(const std::string& name) {
    return Utils::isFile(name);
}

// 工作文件的 SHA-1（调用前需保证文件存在）。
std::string workHash(const std::string& name) {
    return Utils::sha1(Utils::readContentsAsString(name));
}

// 删除工作文件（不存在时忽略）。
void deleteWork(const std::string& name) {
    if (Utils::isFile(name)) {
        std::remove(name.c_str());
    }
}

// 把快照中的一个文件写入工作目录。
void writeWork(const std::string& name, const std::string& content) {
    Utils::writeContents(name, content);
}

// 检查把 target 快照检出时，是否有未被跟踪、未暂存且未被忽略的工作文件
// 会挡在将被覆盖的路径上。
bool hasUntrackedObstacle(const Commit& target, const Commit& head,
                          const Index& index) {
    IgnoreMatcher matcher;
    for (const auto& kv : target.files) {
        const std::string& name = kv.first;
        if (!workExists(name)) {
            continue;
        }
        if (head.files.count(name) > 0) {
            continue;  // 已被当前提交跟踪，允许覆盖
        }
        if (index.added.count(name) > 0) {
            continue;  // 已暂存待添加，允许覆盖
        }
        if (matcher.isIgnored(name)) {
            continue;  // 被忽略，允许覆盖
        }
        return true;
    }
    return false;
}

// 不清理暂存区，仅把工作目录切换到目标快照：
// 删除当前提交跟踪但目标不跟踪的文件，覆盖写入目标跟踪的全部文件。
void checkoutSnapshot(const Commit& target, const Commit& head) {
    for (const auto& kv : head.files) {
        if (target.files.count(kv.first) == 0) {
            deleteWork(kv.first);
        }
    }
    for (const auto& kv : target.files) {
        writeWork(kv.first, blobText(kv.second));
    }
}

// ---------- status 用的小工具 ----------

void printSection(const std::string& title,
                  const std::vector<std::string>& entries) {
    std::cout << "=== " << title << " ===\n";
    for (const auto& entry : entries) {
        std::cout << entry << "\n";
    }
    std::cout << "\n";
}

// ---------- diff / show 用的小工具 ----------

// 取某提交快照中一个文件的原始内容；文件不在快照中时返回空串。
std::string snapshotContent(const Commit& commit, const std::string& name,
                            ObjectStore& store) {
    auto it = commit.files.find(name);
    return it == commit.files.end() ? std::string() : store.get(it->second);
}

// 输出两个提交快照之间的差异（文件名的并集，按字典序）。
void printSnapshotDiff(const Commit& oldCommit, const Commit& newCommit) {
    std::set<std::string> names;
    for (const auto& kv : oldCommit.files) {
        names.insert(kv.first);
    }
    for (const auto& kv : newCommit.files) {
        names.insert(kv.first);
    }

    ObjectStore store;
    for (const auto& name : names) {
        bool oldExists = oldCommit.files.count(name) > 0;
        bool newExists = newCommit.files.count(name) > 0;
        DiffEngine::printDiff(name,
                              snapshotContent(oldCommit, name, store), oldExists,
                              snapshotContent(newCommit, name, store), newExists);
    }
}

// 输出某个提交与工作目录之间的差异（只遍历该提交跟踪的文件）。
void printWorkingDiff(const Commit& commit) {
    ObjectStore store;
    for (const auto& kv : commit.files) {
        bool newExists = Utils::isFile(kv.first);
        std::string newContent;
        if (newExists) {
            newContent = Utils::readContentsAsString(kv.first);
        }
        DiffEngine::printDiff(kv.first, store.get(kv.second), true,
                              newContent, newExists);
    }
}

// show：先输出单条日志，再输出与第一个父提交（或空快照）的差异。
void printShow(const Commit& commit) {
    std::cout << commit.formatEntry();

    Commit parent;  // 初始提交没有父提交：与空快照比较
    if (!commit.parents.empty()) {
        parent = Commit::load(commit.parents[0]);
    }
    printSnapshotDiff(parent, commit);
}

}  // namespace

SomeObj::SomeObj() {}

// ---------------- Subtask 1：init / add / commit / rm ----------------

void SomeObj::init() {
    if (Repository::initialized()) {
        Utils::exitWithMessage(
            "A Gitlite version-control system already exists in the current directory.");
    }
    Repository::createLayout();

    // 立即创建时间戳固定为 0 的初始提交（不跟踪任何文件），
    // 内容与所有仓库一致，因此 id 也始终相同。
    Commit initial;
    initial.timestamp = 0;
    initial.message = "initial commit";
    std::string id = initial.store();

    Repository::writeBranchCommit("master", id);
    Repository::writeHead("refs/heads/master");
}

void SomeObj::add(const std::string& f) {
    if (!Utils::isFile(f)) {
        Utils::exitWithMessage("File does not exist.");
    }
    std::string content = Utils::readContentsAsString(f);

    Commit head = Commit::load(Repository::headCommit());
    Index index = Index::load();

    auto trackedIt = head.files.find(f);
    bool tracked = (trackedIt != head.files.end());

    // 工作文件与当前提交版本相同：清除该文件的一切暂存状态（规则优先）。
    if (tracked && trackedIt->second == Utils::sha1(content)) {
        index.added.erase(f);
        index.removed.erase(f);
        index.save();
        return;
    }

    // 存在但被忽略、尚未被跟踪且尚未暂存的文件：静默成功，不加入暂存区。
    bool stagedAdd = index.added.count(f) > 0;
    if (!tracked && !stagedAdd) {
        IgnoreMatcher matcher;
        if (matcher.isIgnored(f)) {
            return;
        }
    }

    ObjectStore store;
    index.added[f] = store.put(content);
    index.removed.erase(f);
    index.save();
}

void SomeObj::commit(const std::string& message) {//将暂存区保存为新提交，并推进当前分支。
    if (message.empty()) {
        Utils::exitWithMessage("Please enter a commit message.");
    }
    Index index = Index::load();
    if (index.empty()) {
        Utils::exitWithMessage("No changes added to the commit.");
    }

    Commit next;
    next.parents.push_back(Repository::headCommit());
    next.timestamp = static_cast<long long>(std::time(nullptr));
    next.message = message;
    next.files = Commit::load(Repository::headCommit()).files;
    for (const auto& kv : index.added) {
        next.files[kv.first] = kv.second;
    }
    for (const auto& name : index.removed) {
        next.files.erase(name);
    }

    std::string id = next.store();
    Repository::writeBranchCommit(Repository::currentBranch(), id);

    index.clear();
    index.save();
}

void SomeObj::rm(const std::string& f) {
    Commit head = Commit::load(Repository::headCommit());
    Index index = Index::load();

    bool tracked = head.files.count(f) > 0;
    bool stagedAdd = index.added.count(f) > 0;

    // 已暂存待添加但当前提交尚未跟踪：仅取消暂存，保留工作文件。
    if (stagedAdd && !tracked) {
        index.added.erase(f);
        index.save();
        return;
    }
    // 当前提交跟踪该文件：标记待删除，并删除仍存在的工作文件。
    if (tracked) {
        index.added.erase(f);
        index.removed.insert(f);
        index.save();
        deleteWork(f);
        return;
    }
    Utils::exitWithMessage("No reason to remove the file.");
}

// ---------------- Subtask 2：log / global-log / tag ----------------

void SomeObj::log() {
    std::string id = Repository::headCommit();
    while (!id.empty()) {
        Commit commit = Commit::load(id);
        std::cout << commit.formatEntry();
        if (commit.parents.empty()) {  // 初始提交：到达根节点
            break;
        }
        id = commit.parents[0];  // 沿第一个父提交前进
    }
}

void SomeObj::globalLog() {
    for (const auto& id : CommitGraph::reachableCommits()) {
        std::cout << Commit::load(id).formatEntry();
    }
}

void SomeObj::listTags() {
    for (const auto& name : Repository::listTags()) {
        std::cout << name << " " << Repository::tagCommit(name) << "\n";
    }
}

void SomeObj::tag(const std::string& name) {
    if (Repository::tagExists(name)) {
        Utils::exitWithMessage("A tag with that name already exists.");
    }
    Repository::writeTagCommit(name, Repository::headCommit());
}

void SomeObj::tag(const std::string& name, const std::string& revision) {
    if (Repository::tagExists(name)) {
        Utils::exitWithMessage("A tag with that name already exists.");
    }
    std::string id = Refs::resolve(revision);
    if (id.empty()) {
        Utils::exitWithMessage("No commit with that id exists.");
    }
    Repository::writeTagCommit(name, id);
}

// ---------------- Subtask 3：status / branch / rm-branch ----------------

void SomeObj::status() {
    Index index = Index::load();
    Commit head = Commit::load(Repository::headCommit());
    std::string current = Repository::currentBranch();

    // === Branches ===（按名字典序，星号不参与排序）
    std::cout << "=== Branches ===\n";
    for (const auto& branch : Repository::listBranches()) {
        std::cout << (branch == current ? "*" : "") << branch << "\n";
    }
    std::cout << "\n";

    // === Staged Files ===
    {
        std::vector<std::string> entries;
        for (const auto& kv : index.added) {
            entries.push_back(kv.first);
        }
        printSection("Staged Files", entries);
    }

    // === Removed Files ===
    {
        std::vector<std::string> entries(index.removed.begin(),
                                         index.removed.end());
        printSection("Removed Files", entries);
    }

    // === Modifications Not Staged For Commit ===
    {
        std::map<std::string, std::string> mods;
        for (const auto& kv : head.files) {
            const std::string& name = kv.first;
            if (index.removed.count(name) > 0) {
                continue;  // 暂存待删除的文件由 Removed Files 展示
            }
            if (index.added.count(name) > 0) {
                continue;  // 暂存待添加的文件下面按暂存版本比较
            }
            if (!workExists(name)) {
                mods[name] = "deleted";
            } else if (workHash(name) != kv.second) {
                mods[name] = "modified";
            }
        }
        for (const auto& kv : index.added) {
            if (!workExists(kv.first)) {
                mods[kv.first] = "deleted";
            } else if (workHash(kv.first) != kv.second) {
                mods[kv.first] = "modified";
            }
        }
        std::vector<std::string> entries;
        for (const auto& kv : mods) {
            entries.push_back(kv.first + " (" + kv.second + ")");
        }
        printSection("Modifications Not Staged For Commit", entries);
    }

    // === Untracked Files ===
    {
        IgnoreMatcher matcher;
        std::vector<std::string> entries;
        for (const auto& name : Utils::plainFilenamesIn(".")) {
            if (index.added.count(name) > 0) {
                continue;
            }
            bool tracked = head.files.count(name) > 0;
            bool stagedRemove = index.removed.count(name) > 0;
            if (tracked && !stagedRemove) {
                continue;  // 已被跟踪的文件不会出现在未跟踪列表
            }
            // 当前提交跟踪但暂存待删除、又被重新创建的文件：即使被 ignore 也要显示。
            if (!tracked && matcher.isIgnored(name)) {
                continue;
            }
            entries.push_back(name);
        }
        printSection("Untracked Files", entries);
    }
}

void SomeObj::branch(const std::string& b) {
    if (Repository::branchExists(b)) {
        Utils::exitWithMessage("A branch with that name already exists.");
    }
    Repository::writeBranchCommit(b, Repository::headCommit());
}

void SomeObj::rmBranch(const std::string& b) {
    if (!Repository::branchExists(b)) {
        Utils::exitWithMessage("A branch with that name does not exist.");
    }
    if (b == Repository::currentBranch()) {
        Utils::exitWithMessage("Cannot remove the current branch.");
    }
    Repository::removeBranch(b);
}

// ---------------- Subtask 4：checkout / reset ----------------

void SomeObj::checkoutBranch(const std::string& b) {
    if (!Repository::branchExists(b)) {
        Utils::exitWithMessage("No such branch exists.");
    }
    if (b == Repository::currentBranch()) {
        Utils::exitWithMessage("No need to checkout the current branch.");
    }

    Commit head = Commit::load(Repository::headCommit());
    Commit target = Commit::load(Repository::branchCommit(b));
    Index index = Index::load();
    if (hasUntrackedObstacle(target, head, index)) {
        Utils::exitWithMessage(
            "There is an untracked file in the way; delete it, or add and commit it first.");
    }

    checkoutSnapshot(target, head);
    Repository::writeHead("refs/heads/" + b);
    index.clear();
    index.save();
}

void SomeObj::checkoutFile(const std::string& f) {
    Commit head = Commit::load(Repository::headCommit());
    auto it = head.files.find(f);
    if (it == head.files.end()) {
        Utils::exitWithMessage("File does not exist in that commit.");
    }
    writeWork(f, blobText(it->second));
}

void SomeObj::checkoutFileInCommit(const std::string& rev,
                                   const std::string& f) {
    std::string id = Refs::resolve(rev);
    if (id.empty()) {
        Utils::exitWithMessage("No commit with that id exists.");
    }
    Commit commit = Commit::load(id);
    auto it = commit.files.find(f);
    if (it == commit.files.end()) {
        Utils::exitWithMessage("File does not exist in that commit.");
    }
    writeWork(f, blobText(it->second));
}

void SomeObj::reset(const std::string& rev) {
    std::string id = Refs::resolve(rev);
    if (id.empty()) {
        Utils::exitWithMessage("No commit with that id exists.");
    }

    Commit target = Commit::load(id);
    Commit head = Commit::load(Repository::headCommit());
    Index index = Index::load();
    if (hasUntrackedObstacle(target, head, index)) {
        Utils::exitWithMessage(
            "There is an untracked file in the way; delete it, or add and commit it first.");
    }

    checkoutSnapshot(target, head);
    Repository::writeBranchCommit(Repository::currentBranch(), id);
    index.clear();
    index.save();
}

// ---------------- Subtask 5：merge ----------------

void SomeObj::merge(const std::string& b) {
    Index index = Index::load();
    if (!index.empty()) {
        Utils::exitWithMessage("You have uncommitted changes.");
    }
    if (!Repository::branchExists(b)) {
        Utils::exitWithMessage("A branch with that name does not exist.");
    }
    if (b == Repository::currentBranch()) {
        Utils::exitWithMessage("Cannot merge a branch with itself.");
    }

    std::string currentId = Repository::headCommit();
    std::string givenId = Repository::branchCommit(b);
    std::string baseId = CommitGraph::mergeBase(currentId, givenId);

    // 给定分支已是当前分支的祖先。
    if (baseId == givenId) {
        Utils::message("Given branch is an ancestor of the current branch.");
        return;
    }

    Commit head = Commit::load(currentId);

    // 快进：当前分支头就是分割点。
    if (baseId == currentId) {
        Commit target = Commit::load(givenId);
        if (hasUntrackedObstacle(target, head, index)) {
            Utils::exitWithMessage(
                "There is an untracked file in the way; delete it, or add and commit it first.");
        }
        checkoutSnapshot(target, head);
        Repository::writeBranchCommit(Repository::currentBranch(), givenId);
        index.clear();
        index.save();
        Utils::message("Current branch fast-forwarded.");
        return;
    }

    // 普通合并：按分割点、当前、给定三方的版本决定每个路径。
    Commit base = Commit::load(baseId);
    Commit given = Commit::load(givenId);
    ObjectStore store;

    std::set<std::string> names;
    for (const auto& kv : base.files) names.insert(kv.first);
    for (const auto& kv : head.files) names.insert(kv.first);
    for (const auto& kv : given.files) names.insert(kv.first);

    std::map<std::string, std::string> mergedFiles = head.files;
    std::vector<std::string> toWrite;    // 需要写入工作目录的路径
    std::vector<std::string> toDelete;   // 需要从工作目录删除的路径
    std::vector<std::string> conflicts;  // 冲突路径

    for (const auto& name : names) {
        auto baseIt = base.files.find(name);
        auto curIt = head.files.find(name);
        auto givenIt = given.files.find(name);
        bool hasBase = baseIt != base.files.end();
        bool hasCur = curIt != head.files.end();
        bool hasGiven = givenIt != given.files.end();

        bool changedCur = (hasCur != hasBase)
                || (hasCur && curIt->second != baseIt->second);
        bool changedGiven = (hasGiven != hasBase)
                || (hasGiven && givenIt->second != baseIt->second);

        if (!changedCur && !changedGiven) {
            continue;  // 两边都未修改：保持当前
        }
        if (changedCur && !changedGiven) {
            continue;  // 只有当前分支改过：保持当前
        }
        if (!changedCur && changedGiven) {
            // 只有给定分支改过：采用给定版本
            if (hasGiven) {
                mergedFiles[name] = givenIt->second;
                toWrite.push_back(name);
            } else {
                mergedFiles.erase(name);
                toDelete.push_back(name);
            }
            continue;
        }

        // 两边都修改过
        if (hasCur && hasGiven && curIt->second == givenIt->second) {
            continue;  // 改成了同样的内容
        }
        if (!hasCur && !hasGiven) {
            continue;  // 两边都删除了
        }
        // 冲突：整体替换为三行标记包裹的内容
        std::string curText = hasCur ? store.get(curIt->second) : std::string();
        std::string givenText = hasGiven ? store.get(givenIt->second) : std::string();
        std::string content = Merger::conflictContent(curText, givenText);
        mergedFiles[name] = store.put(content);
        toWrite.push_back(name);
        conflicts.push_back(name);
    }

    // 未跟踪文件检查：只针对本次合并实际会写入或删除的路径。
    IgnoreMatcher matcher;
    for (const auto& name : toWrite) {
        if (!workExists(name) || head.files.count(name) > 0
                || matcher.isIgnored(name)) {
            continue;
        }
        Utils::exitWithMessage(
            "There is an untracked file in the way; delete it, or add and commit it first.");
    }
    for (const auto& name : toDelete) {
        if (!workExists(name) || head.files.count(name) > 0
                || matcher.isIgnored(name)) {
            continue;
        }
        Utils::exitWithMessage(
            "There is an untracked file in the way; delete it, or add and commit it first.");
    }

    // 应用工作目录改动
    for (const auto& name : toWrite) {
        writeWork(name, store.get(mergedFiles[name]));
    }
    for (const auto& name : toDelete) {
        deleteWork(name);
    }

    // 创建合并提交（即使没有文件变化也要创建）
    Commit merged;
    merged.parents.push_back(currentId);
    merged.parents.push_back(givenId);
    merged.timestamp = static_cast<long long>(std::time(nullptr));
    merged.message = "Merged " + b + " into " + Repository::currentBranch() + ".";
    merged.files = mergedFiles;
    std::string mergedId = merged.store();
    Repository::writeBranchCommit(Repository::currentBranch(), mergedId);

    index.clear();
    index.save();

    if (!conflicts.empty()) {
        Utils::message("Encountered a merge conflict.");
    }
}

// ---------------- Bonus-1：add-remote / rm-remote / push / fetch / pull ----------------

void SomeObj::addRemote(const std::string&, const std::string&) {
    // TODO: 保存远程仓库地址（本实现选择 diff/show 作为 Bonus）
}

void SomeObj::rmRemote(const std::string&) {
    // TODO: 删除远程仓库信息（本实现选择 diff/show 作为 Bonus）
}

void SomeObj::push(const std::string&, const std::string&) {
    // TODO: 将当前分支的提交推送到远程分支（本实现选择 diff/show 作为 Bonus）
}

void SomeObj::fetch(const std::string&, const std::string&) {
    // TODO: 将远程分支的提交与 blob 复制到本地（本实现选择 diff/show 作为 Bonus）
}

void SomeObj::pull(const std::string&, const std::string&) {
    // TODO: fetch 后将取回的分支合并到当前分支（本实现选择 diff/show 作为 Bonus）
}

// ---------------- Bonus-2：diff / show ----------------

void SomeObj::diff() {
    printWorkingDiff(Commit::load(Repository::headCommit()));
}

void SomeObj::diffWithCommit(const std::string& rev) {
    std::string id = Refs::resolve(rev);
    if (id.empty()) {
        Utils::exitWithMessage("No commit with that id exists.");
    }
    printWorkingDiff(Commit::load(id));
}

void SomeObj::diffBetween(const std::string& rev1, const std::string& rev2) {
    std::string id1 = Refs::resolve(rev1);
    std::string id2 = Refs::resolve(rev2);
    if (id1.empty() || id2.empty()) {
        Utils::exitWithMessage("No commit with that id exists.");
    }
    printSnapshotDiff(Commit::load(id1), Commit::load(id2));
}

void SomeObj::show() {
    printShow(Commit::load(Repository::headCommit()));
}

void SomeObj::show(const std::string& rev) {
    std::string id = Refs::resolve(rev);
    if (id.empty()) {
        Utils::exitWithMessage("No commit with that id exists.");
    }
    printShow(Commit::load(id));
}