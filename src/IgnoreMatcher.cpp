#include "../include/IgnoreMatcher.h"
#include "../include/Utils.h"

#include <sstream>

IgnoreMatcher::IgnoreMatcher() {
    const std::string ignoreFile = ".gitliteignore";
    if (!Utils::isFile(ignoreFile)) {
        return;
    }
    std::istringstream in(Utils::readContentsAsString(ignoreFile));
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty() || line[0] == '#') {
            continue;
        }
        bool negate = false;
        if (line[0] == '!') {
            negate = true;
            line.erase(0, 1);
        }
        if (!line.empty() && line[0] == '/') {
            line.erase(0, 1);
        }
        if (line.empty()) {
            continue;
        }
        rules.push_back({negate, line});
    }
}

bool IgnoreMatcher::isIgnored(const std::string& name) const {
    bool ignored = false;
    for (const auto& rule : rules) {
        if (matchGlob(rule.pattern, name)) {
            ignored = !rule.negate;
        }
    }
    return ignored;
}

bool IgnoreMatcher::matchGlob(const std::string& pattern, const std::string& name) {
    size_t p = 0;
    size_t s = 0;
    size_t starP = std::string::npos;
    size_t starS = 0;

    while (s < name.size()) {
        bool hasCurrent = (p < pattern.size());
        bool escaped = hasCurrent && pattern[p] == '\\' && p + 1 < pattern.size();

        if (hasCurrent && !escaped && pattern[p] == '*') {
            starP = p;
            starS = s;
            ++p;
        } else if (escaped && pattern[p + 1] == name[s]) {
            p += 2;
            ++s;
        } else if (hasCurrent && !escaped && (pattern[p] == '?' || pattern[p] == name[s])) {
            ++p;
            ++s;
        } else if (starP != std::string::npos) {
            p = starP + 1;
            ++starS;
            s = starS;
        } else {
            return false;
        }
    }
    while (p < pattern.size()) {
        if (pattern[p] != '*') {
            return false;
        }
        ++p;
    }
    return true;
}