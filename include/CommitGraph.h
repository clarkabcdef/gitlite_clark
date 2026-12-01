#ifndef COMMITGRAPH_H
#define COMMITGRAPH_H

#include <string>
#include <vector>
#include <set>

// 提交图算法：从所有引用出发的图遍历与排序。
class CommitGraph {
public:
    // 从所有本地分支、标签（以及将来的远程跟踪分支）指向的提交出发，
    // 沿全部父引用收集可达提交；每个提交只出现一次。
    // 返回按提交时间降序、同时间按完整 id 字典序升序排列的提交 id。
    static std::vector<std::string> reachableCommits();

    // 从 commitId 出发的全部祖先（含自身）。
    static std::set<std::string> ancestorSet(const std::string& commitId);

    // 按规范求分割点：先收集 commitA 的全部祖先，再从 commitB 开始
    // 广度优先搜索（父引用按存储顺序入队），第一个属于祖先集的提交即分割点；
    // 没有公共祖先时返回空串。
    static std::string mergeBase(const std::string& commitA, const std::string& commitB);
};

#endif // COMMITGRAPH_H