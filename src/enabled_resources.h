// The resources that the mods and the settings request, and the set that the plugin can handle.
// No Windows or game code.
#pragma once

#include "resource_rules.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace construction_resources {

// A resource record holds its name inline, with the end character.
constexpr std::size_t kNameSize = 32;
constexpr std::size_t kMaxResources = 64;

// Slot classes go into saves. NEVER change these values or the calculation.
constexpr int kAluminiumSlotClass = 1001;
constexpr int kAdditionalSlotBase = 0x40000000;

constexpr int slotClassFor(std::string_view name)
{
    if (name == "aluminium") {
        return kAluminiumSlotClass;
    }
    std::uint32_t hash = 2166136261u; // FNV-1a, 32 bits.
    for (const char c : name) {
        hash = (hash ^ static_cast<unsigned char>(c)) * 16777619u;
    }
    return kAdditionalSlotBase | static_cast<int>(hash & 0x3FFFFFFFu);
}

constexpr bool isAdditionalSlotClass(int slotClass)
{
    return slotClass == kAluminiumSlotClass || slotClass >= kAdditionalSlotBase;
}

constexpr bool validResourceName(std::string_view name)
{
    if (name.empty() || name.size() >= kNameSize) {
        return false;
    }
    for (const char c : name) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
              c == '.')) {
            return false;
        }
    }
    return true;
}

// The vanilla resources that have a setting. The order is the order of the settings file and of the rows.
inline constexpr const char* kKnownResources[] = {
    "aluminium", "wood",      "yellowcake", "waste_plastic",
    "plants",    "chemicals", "fabric",     "alcohol",      "food", "clothes", "plastics", "eletronics", "explosives",
    "rawgravel", "coal",      "rawcoal",    "iron",         "rawiron", "bauxite", "rawbauxite", "uranium",
};

inline bool resourceBefore(std::string_view a, std::string_view b)
{
    const auto rank = [](std::string_view name) {
        return std::find(std::begin(kKnownResources), std::end(kKnownResources), name);
    };
    const auto first = rank(a);
    const auto second = rank(b);
    return first != second ? first < second : a < b;
}

enum class RequestResult { Recorded, BadName, Closed, Full };

struct Request {
    std::string name;
    std::string origin; // "settings" or the name of a mod. More than one is separated with commas.
};

class Requests {
public:
    RequestResult add(std::string_view name, std::string_view origin)
    {
        if (closed_) {
            return RequestResult::Closed;
        }
        if (!validResourceName(name)) {
            return RequestResult::BadName;
        }
        const auto found = std::find_if(entries_.begin(), entries_.end(),
                                        [name](const Request& entry) { return entry.name == name; });
        if (found != entries_.end()) {
            const std::string list = ", " + found->origin + ",";
            if (list.find(", " + std::string(origin) + ",") == std::string::npos) {
                found->origin += ", " + std::string(origin);
            }
            return RequestResult::Recorded;
        }
        if (entries_.size() >= kMaxResources) {
            return RequestResult::Full;
        }
        entries_.push_back({std::string(name), std::string(origin)});
        return RequestResult::Recorded;
    }

    // A setting of 0 adds nothing. Thus it does not remove the request of a mod.
    RequestResult setting(std::string_view name, bool on)
    {
        return on ? add(name, "settings") : RequestResult::Recorded;
    }

    // Keep costs separate until all plugins have made their explicit requests.
    // The same material can occur in many stages. Keep only the first item.
    void detect(std::string_view name, std::string_view item)
    {
        if (!closed_ && validResourceName(name) && !isNativeConstructionResource(name)) {
            costs_.try_emplace(std::string(name), item);
        }
    }

    bool contains(std::string_view name) const
    {
        return costs_.contains(name) || requested(name);
    }

    // Explicit requests have priority for the 64 rows and for saved slot classes.
    std::vector<Request> ordered() const
    {
        std::vector<Request> result = entries_;
        for (const auto& [name, item] : costs_) {
            if (!requested(name)) {
                result.push_back({name, item});
            }
        }
        const auto before = [](const Request& a, const Request& b) { return resourceBefore(a.name, b.name); };
        const auto middle = result.begin() + entries_.size();
        std::sort(result.begin(), middle, before);
        std::sort(middle, result.end(), before);
        return result;
    }

    void close() { closed_ = true; }
    bool closed() const { return closed_; }

private:
    bool requested(std::string_view name) const
    {
        return std::any_of(entries_.begin(), entries_.end(),
                           [name](const Request& entry) { return entry.name == name; });
    }

    std::vector<Request> entries_;
    std::map<std::string, std::string, std::less<>> costs_;
    bool closed_ = false;
};

// The data of a resource record that the rules use.
struct ResourceInfo {
    std::array<TransportBlock, kTransportClassCount> blocks;
    int textId;
};

struct EnabledResource {
    char name[kNameSize];
    int slotClass;
    TruckType truck;
    int textId;
    std::string origin;
};

// The resources that the plugin handles. It does not change after resolve.
class EnabledSet {
public:
    // lookup(name, info) is false for an unknown resource.
    // Report refusals until the office reaches the row limit. Report that limit once.
    template <class Lookup, class Refuse>
    void resolve(const std::vector<Request>& requests, Lookup lookup, Refuse refuse)
    {
        entries_.clear();
        entries_.reserve(std::min(requests.size(), kMaxResources));
        for (const Request& request : requests) {
            const char* const name = request.name.c_str();
            if (entries_.size() == kMaxResources) {
                refuse(name, "too many resources", "");
                break;
            }
            if (!validResourceName(request.name)) {
                refuse(name, "bad name", "");
                continue;
            }
            if (isNativeConstructionResource(request.name)) {
                refuse(name, "native construction resource", "");
                continue;
            }
            ResourceInfo info{};
            if (!lookup(name, info)) {
                refuse(name, "unknown resource", "");
                continue;
            }
            const TruckType truck = additionalTruck(request.name, info.blocks);
            if (truck == TruckType::None) {
                refuse(name, "no suitable truck", "");
                continue;
            }
            const int slotClass = slotClassFor(request.name);
            if (const EnabledResource* earlier = bySlotClass(slotClass)) {
                refuse(name, "slot class collision with", earlier->name);
                continue;
            }
            EnabledResource entry{{}, slotClass, truck, info.textId, request.origin};
            std::memcpy(entry.name, name, request.name.size() + 1);
            entries_.push_back(entry);
        }
        // Keep the office rows in the same order if a request moves to building.ini.
        std::sort(entries_.begin(), entries_.end(), [](const EnabledResource& a, const EnabledResource& b) {
            return resourceBefore(a.name, b.name);
        });
    }

    const EnabledResource* bySlotClass(int slotClass) const
    {
        for (const EnabledResource& entry : entries_) {
            if (entry.slotClass == slotClass) {
                return &entry;
            }
        }
        return nullptr;
    }

    // `name` can be the inline name of a resource record. The slot class is the hash of the name.
    const EnabledResource* byName(const char* name) const
    {
        if (!name || entries_.empty()) {
            return nullptr;
        }
        const void* const end = std::memchr(name, 0, kNameSize);
        if (!end) {
            return nullptr;
        }
        const std::string_view text(name, static_cast<std::size_t>(static_cast<const char*>(end) - name));
        const EnabledResource* const entry = bySlotClass(slotClassFor(text));
        return entry && text == entry->name ? entry : nullptr;
    }

    const std::vector<EnabledResource>& all() const { return entries_; }

private:
    std::vector<EnabledResource> entries_;
};

} // namespace construction_resources
