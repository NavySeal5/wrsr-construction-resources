// Read the building declarations and explicit construction costs of a Workshop item.
#pragma once

#include "resource_rules.h"

#include <charconv>
#include <cmath>
#include <string_view>

namespace construction_resources {

namespace building_files {

inline std::string_view token(std::string_view& line)
{
    const auto first = line.find_first_not_of(" \t");
    if (first == std::string_view::npos) {
        return {};
    }
    line.remove_prefix(first);
    if (line.front() == '"') {
        const auto end = line.find('"', 1);
        if (end == std::string_view::npos) {
            return {};
        }
        const auto word = line.substr(1, end - 1);
        line.remove_prefix(end + 1);
        return word;
    }
    const auto word = line.substr(0, line.find_first_of(" \t"));
    line.remove_prefix(word.size());
    return word;
}

template <class Visit>
void declarations(std::string_view file, std::string_view keyword, Visit visit)
{
    if (file.starts_with("\xEF\xBB\xBF")) {
        file.remove_prefix(3);
    }
    while (!file.empty()) {
        const auto end = file.find_first_of("\r\n");
        auto line = file.substr(0, end);
        file.remove_prefix(end == std::string_view::npos ? file.size() : end + 1);
        const auto key = token(line);
        if (key == "$END" || key == "end" || key == "END") {
            break;
        }
        if (key == keyword) {
            visit(line);
        }
    }
}

} // namespace building_files

template <class Visit>
void forEachBuilding(std::string_view manifest, Visit visit)
{
    building_files::declarations(manifest, "$OBJECT_BUILDING", [&](std::string_view line) {
        const auto folder = building_files::token(line);
        if (!folder.empty()) {
            visit(folder);
        }
    });
}

template <class Visit>
void forEachAdditionalCost(std::string_view building, Visit visit)
{
    building_files::declarations(building, "$COST_RESOURCE", [&](std::string_view line) {
        const auto name = building_files::token(line);
        auto amount = building_files::token(line);
        if (amount.starts_with('+')) {
            amount.remove_prefix(1);
        }
        if (name.empty() || isNativeConstructionResource(name) || amount.empty()) {
            return;
        }
        float quantity = 0;
        const auto end = amount.data() + amount.size();
        const auto parsed = std::from_chars(amount.data(), end, quantity);
        if (parsed.ec == std::errc{} && parsed.ptr == end && std::isfinite(quantity) && quantity > 0) {
            visit(name);
        }
    });
}

} // namespace construction_resources
