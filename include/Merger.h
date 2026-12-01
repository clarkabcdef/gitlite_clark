#ifndef MERGER_H
#define MERGER_H

#include <string>

// 三路合并的冲突处理：把冲突文件整体替换为三行标记包裹的内容。
class Merger {
public:
    // 构造冲突文件内容：
    //   <<<<<<< HEAD
    //   <当前分支版本>
    //   =======
    //   <给定分支版本>
    //   >>>>>>>
    // 版本不存在视为空文件（不产生额外空行）；内容不以换行结尾时先补换行；
    // 最终文件以 >>>>>>> 后的换行结束。
    static std::string conflictContent(const std::string& current,
                                       const std::string& given);

private:
    static std::string ensureFinalNewline(const std::string& content);
};

#endif // MERGER_H