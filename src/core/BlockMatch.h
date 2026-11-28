#pragma once

// Block name patterns for find_blocks. Pure. A pattern is one or more names separated by commas;
// each may use `*` for any run of characters, and `minecraft:` is implied when no namespace is
// given: "oak_log", "*_log", "oak_log,birch_log", "minecraft:*_ore".

#include <string>
#include <string_view>
#include <vector>

namespace karakuri {

// Glob match with `*` only.
inline bool globMatch(std::string_view s, std::string_view p) {
    size_t si = 0, pi = 0, star = std::string_view::npos, mark = 0;
    while (si < s.size()) {
        if (pi < p.size() && p[pi] == '*') {
            star = pi++;
            mark = si;
        } else if (pi < p.size() && p[pi] == s[si]) {
            ++pi;
            ++si;
        } else if (star != std::string_view::npos) {
            pi = star + 1;
            si = ++mark;
        } else {
            return false;
        }
    }
    while (pi < p.size() && p[pi] == '*') ++pi;
    return pi == p.size();
}

class BlockPattern {
public:
    explicit BlockPattern(std::string_view text) {
        size_t start = 0;
        while (start <= text.size()) {
            size_t end  = text.find(',', start);
            auto   item = text.substr(start, end == std::string_view::npos ? text.size() - start : end - start);
            while (!item.empty() && item.front() == ' ') item.remove_prefix(1);
            while (!item.empty() && item.back() == ' ') item.remove_suffix(1);
            if (!item.empty()) mParts.push_back(item.find(':') == std::string_view::npos ? "minecraft:" + std::string(item) : std::string(item));
            if (end == std::string_view::npos) break;
            start = end + 1;
        }
    }
    [[nodiscard]] bool empty() const { return mParts.empty(); }
    [[nodiscard]] bool matches(std::string_view name) const {
        for (auto const& p : mParts)
            if (globMatch(name, p)) return true;
        return false;
    }
    [[nodiscard]] std::vector<std::string> const& parts() const { return mParts; }

private:
    std::vector<std::string> mParts;
};

} // namespace karakuri
