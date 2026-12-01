#include "../include/Merger.h"

std::string Merger::ensureFinalNewline(const std::string& content) {
    if (content.empty()) {
        return "";  // 该分支已删除文件：视为空文件，不产生额外空行
    }
    if (content.back() == '\n') {
        return content;
    }
    return content + "\n";
}

std::string Merger::conflictContent(const std::string& current,
                                    const std::string& given) {
    std::string out = "<<<<<<< HEAD\n";
    out += ensureFinalNewline(current);
    out += "=======\n";
    out += ensureFinalNewline(given);
    out += ">>>>>>>\n";
    return out;
}