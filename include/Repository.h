#ifndef REPOSITORY_H
#define REPOSITORY_H

#include <string>
#include <vector>

// 仓库的持久化布局：
//   .gitlite/HEAD                      当前分支引用，内容形如 "ref: refs/heads/master"
//   .gitlite/refs/heads/<分支名>       分支头提交 id
//   .gitlite/refs/tags/<标签名>        标签目标提交 id
//   .gitlite/objects/<前2位>/<后38位>  对象库（blob 与 commit 同库，按内容哈希存放）
//   .gitlite/index                     暂存区
//
// 注意：main.cpp 的 checkCWD 依赖 getGitliteDir()，请保留该方法。
class Repository {
public:
    // 元数据目录名，即 ".gitlite"
    static std::string getGitliteDir();

    // 路径辅助
    static std::string path(const std::string& sub);       // .gitlite/<sub>
    static std::string indexPath();                        // .gitlite/index
    static std::string headPath();                         // .gitlite/HEAD
    static std::string objectPath(const std::string& id);  // .gitlite/objects/xx/yyyy...
    static std::string headsDirPath();                     // .gitlite/refs/heads
    static std::string tagsDirPath();                      // .gitlite/refs/tags
    static std::string branchRefPath(const std::string& branch);  // .gitlite/refs/heads/<branch>
    static std::string tagRefPath(const std::string& tag);        // .gitlite/refs/tags/<tag>

    // 状态查询与初始化
    static bool initialized();       // 当前目录是否存在 .gitlite
    static void createLayout();      // 创建目录骨架（不写入任何引用内容）

    // HEAD 与引用
    static std::string readHeadRef();  // 读 HEAD，返回去掉 "ref: " 的引用路径，如 "refs/heads/master"
    static std::string currentBranch();  // 由 HEAD 解析出当前分支名，如 "master"
    static std::string headCommit();     // 当前分支指向的提交 id
    static void writeHead(const std::string& ref);  // 写入 "ref: <ref>"

    static std::string readRef(const std::string& refPath);  // 读取引用文件内容（去除行尾换行）
    static void writeRef(const std::string& refPath, const std::string& commitId);

    // 分支
    static bool branchExists(const std::string& branch);
    static std::string branchCommit(const std::string& branch);
    static void writeBranchCommit(const std::string& branch, const std::string& id);
    static void removeBranch(const std::string& branch);  // 删除分支引用文件
    static std::vector<std::string> listBranches();  // 分支名字典序

    // 标签
    static bool tagExists(const std::string& tag);
    static std::string tagCommit(const std::string& tag);
    static void writeTagCommit(const std::string& tag, const std::string& id);
    static std::vector<std::string> listTags();      // 标签名字典序
};

#endif // REPOSITORY_H