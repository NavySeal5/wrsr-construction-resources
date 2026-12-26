// Parser for the construction_resources.txt file of a mod. No Windows or game code.
#pragma once

#include "enabled_resources.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace construction_resources {

constexpr std::size_t kMaxRequestFileSize = 64 * 1024;
constexpr std::size_t kMaxInvalidReports = 8;

struct RequestFile {
    std::vector<std::string> names;
    std::vector<std::string> invalid; // The first invalid lines.
    bool tooMany = false;             // Names after the limit are ignored.
};

// One internal name in each line. Empty lines and lines that start with ; or # are ignored.
inline RequestFile parseRequestFile(std::string_view bytes)
{
    RequestFile result;
    if (bytes.starts_with("\xEF\xBB\xBF")) {
        bytes.remove_prefix(3);
    }
    while (!bytes.empty()) {
        const std::size_t end = bytes.find('\n');
        std::string_view line = bytes.substr(0, end);
        bytes.remove_prefix(end == std::string_view::npos ? bytes.size() : end + 1);
        const std::size_t first = line.find_first_not_of(" \t\r");
        if (first == std::string_view::npos) {
            continue;
        }
        line = line.substr(first, line.find_last_not_of(" \t\r") - first + 1);
        if (line.front() == ';' || line.front() == '#') {
            continue;
        }
        if (!validResourceName(line)) {
            if (result.invalid.size() < kMaxInvalidReports) {
                result.invalid.emplace_back(line.substr(0, kNameSize));
            }
        } else if (result.names.size() >= kMaxResources) {
            result.tooMany = true;
        } else {
            result.names.emplace_back(line);
        }
    }
    return result;
}

} // namespace construction_resources
