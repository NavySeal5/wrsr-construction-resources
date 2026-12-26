// Rules of the construction office on game memory. No Windows code and no game calls: the callers give
// the pointers and the game functions, so the tests can use fake buffers.
#pragma once

#include "enabled_resources.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <vector>

namespace construction_resources {

// Offsets in the game 1.2.0.9.
constexpr std::size_t kWorldMaterials = 0xC338;     // vector of Resource*
constexpr std::size_t kResourceName = 0x0;          // inline characters
constexpr std::size_t kResourceTextId = 0x40;       // int
constexpr std::size_t kResourceClasses = 0xCC;      // transport class blocks
constexpr std::size_t kClassBlockSize = 0x20;
constexpr std::size_t kClassSecondary = 0x1C;       // one byte in a class block
constexpr std::size_t kBuildingDefinition = 0x318;
constexpr std::size_t kSiteOffices = 0x880;         // vector of Building*
constexpr std::size_t kOfficeVehicles = 0xC70;      // vector of Vehicle*
constexpr std::size_t kOfficeSlots = 0xF78;         // vector of SourceSlot
constexpr std::size_t kVehicleOrder = 0x50C;
constexpr std::size_t kVehicleDefinition = 0x1748;
constexpr std::size_t kDefinitionType = 0x2B8;
constexpr std::size_t kDefinitionClass = 0x8650;
constexpr std::size_t kJobSite = 0x0;
constexpr std::size_t kJobSource = 0x8;
constexpr std::size_t kJobVehicle = 0x10;
constexpr std::size_t kJobResource = 0x20;
constexpr std::size_t kBuildingStorages = 0x970;    // vector of storage groups
constexpr std::size_t kStorageGroupSize = 0xE0;
constexpr std::size_t kStorageEntries = 0x0;        // vector of 16-byte entries in a group
constexpr std::size_t kStorageEntrySize = 0x10;     // an entry starts with a Resource*
constexpr std::size_t kStorageFlag = 0x84;          // one byte; the game skips the group if it is set
constexpr std::size_t kStorageClass = 0x90;
constexpr int kWasteClass = 0x11;
constexpr std::size_t kDefinitionBuildingType = 0x368; // in a building definition
constexpr std::size_t kDefinitionSubtype = 0x36C;
constexpr std::size_t kDefinitionSlots = 0x3D0;        // vector of SourceSlot
constexpr std::size_t kWorldConnected = 0x14530;       // vector of Building*, filled by 446DF0
constexpr int kConstructionOffice = 0xC;
constexpr int kNoSubtype = 0x1E; // Helicopter and maintenance offices have other values.
constexpr int kSteelSlotClass = 1;

// The native list has nine materials. Additional resources come after them.
constexpr std::size_t kNativeMaterialCount = 9;

template <class T>
struct GameVector {
    T* begin;
    T* end;
    T* capacity;
};

using PointerVector = GameVector<void*>;

struct SourceSlot {
    void* source;
    int slotClass; // 0 is for workers.
    int padding;
};

template <class T>
T readAt(const void* object, std::size_t offset)
{
    T value;
    std::memcpy(&value, static_cast<const unsigned char*>(object) + offset, sizeof(value));
    return value;
}

template <class T>
void writeAt(void* object, std::size_t offset, const T& value)
{
    std::memcpy(static_cast<unsigned char*>(object) + offset, &value, sizeof(value));
}

inline bool hasName(const void* resource, const char* name, std::size_t sizeWithEnd)
{
    return std::memcmp(static_cast<const unsigned char*>(resource) + kResourceName, name, sizeWithEnd) == 0;
}

inline std::array<TransportBlock, kTransportClassCount> readBlocks(const void* resource)
{
    std::array<TransportBlock, kTransportClassCount> blocks{};
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        const std::size_t block = kResourceClasses + i * kClassBlockSize;
        blocks[i] = {readAt<float>(resource, block), readAt<std::uint8_t>(resource, block + kClassSecondary) != 0};
    }
    return blocks;
}

// The enabled entry of a resource record, or nullptr.
inline const EnabledResource* enabledResource(const void* resource, const EnabledSet& set)
{
    return resource ? set.byName(static_cast<const char*>(resource) + kResourceName) : nullptr;
}

inline ResourceInfo readResourceInfo(const void* resource)
{
    return {readBlocks(resource), readAt<int>(resource, kResourceTextId)};
}

// A vehicle on the road with this truck type. Rail vehicles (types 3 to 6) and helicopters (type A)
// are out of scope.
inline bool isRoadTruck(const void* vehicle, TruckType truck)
{
    if (!vehicle || truck == TruckType::None) {
        return false;
    }
    const void* definition = readAt<const void*>(vehicle, kVehicleDefinition);
    if (!definition || fromClass(readAt<int>(definition, kDefinitionClass)) != truck) {
        return false;
    }
    const int type = readAt<int>(definition, kDefinitionType);
    return (type < 3 || type > 6) && type != 0xA;
}

// True when a storage group of the building has an entry for the resource. The game function 446320 does
// not do this for a cargo station.
inline bool listsResource(const void* building, const void* resource)
{
    if (!building || !resource) {
        return false;
    }
    const auto groups = readAt<GameVector<unsigned char>>(building, kBuildingStorages);
    for (const unsigned char* group = groups.begin; group != groups.end; group += kStorageGroupSize) {
        if (readAt<std::uint8_t>(group, kStorageFlag) != 0 || readAt<int>(group, kStorageClass) == kWasteClass) {
            continue;
        }
        const auto entries = readAt<GameVector<unsigned char>>(group, kStorageEntries);
        for (const unsigned char* entry = entries.begin; entry != entries.end; entry += kStorageEntrySize) {
            if (readAt<const void*>(entry, 0) == resource) {
                return true;
            }
        }
    }
    return false;
}

inline bool contains(const PointerVector& values, const void* value)
{
    return std::find(values.begin, values.end, value) != values.end;
}

inline bool hasTruck(const PointerVector& vehicles, TruckType truck)
{
    return std::any_of(vehicles.begin, vehicles.end,
                       [truck](const void* vehicle) { return isRoadTruck(vehicle, truck); });
}

// The trucks of one type in a vehicle list, in the same order.
inline std::vector<void*> trucksOfType(const PointerVector& vehicles, TruckType truck)
{
    std::vector<void*> trucks;
    std::copy_if(vehicles.begin, vehicles.end, std::back_inserter(trucks),
                 [truck](const void* vehicle) { return isRoadTruck(vehicle, truck); });
    return trucks;
}

inline bool hasSlot(const GameVector<SourceSlot>& slots, int slotClass)
{
    return std::any_of(slots.begin, slots.end,
                       [slotClass](const SourceSlot& slot) { return slot.slotClass == slotClass; });
}

// The classes of the rows that a road construction office definition does not have, in the fixed order.
// Empty for all other definitions.
inline std::vector<int> missingSourceRows(const void* definition, const EnabledSet& set)
{
    std::vector<int> missing;
    if (readAt<int>(definition, kDefinitionBuildingType) != kConstructionOffice ||
        readAt<int>(definition, kDefinitionSubtype) != kNoSubtype) {
        return missing;
    }
    const auto slots = readAt<GameVector<SourceSlot>>(definition, kDefinitionSlots);
    if (!hasSlot(slots, kSteelSlotClass)) {
        return missing;
    }
    for (const EnabledResource& entry : set.all()) {
        if (!hasSlot(slots, entry.slotClass)) {
            missing.push_back(entry.slotClass);
        }
    }
    return missing;
}

// For the load of a building. The game keeps the loaded list if it has the length of the definition list.
// True when the lengths are equal, the classes differ and one list has an additional class. Then the game
// must make the list again.
inline bool rowsNeedRebuild(const void* building)
{
    const void* definition = readAt<const void*>(building, kBuildingDefinition);
    if (!definition) {
        return false;
    }
    const auto wanted = readAt<GameVector<SourceSlot>>(definition, kDefinitionSlots);
    const auto loaded = readAt<GameVector<SourceSlot>>(building, kOfficeSlots);
    if (wanted.end - wanted.begin != loaded.end - loaded.begin) {
        return false;
    }
    bool differ = false;
    bool additional = false;
    for (std::ptrdiff_t i = 0; i < wanted.end - wanted.begin; ++i) {
        differ = differ || wanted.begin[i].slotClass != loaded.begin[i].slotClass;
        additional = additional || isAdditionalSlotClass(wanted.begin[i].slotClass) ||
            isAdditionalSlotClass(loaded.begin[i].slotClass);
    }
    return differ && additional;
}

// The source that can supply the resource. Only the source in the row of its class can supply it. The stock
// test, the score and the dispatch all use this function.
template <class Holds, class HasStock>
void* findSource(const void* office, void* resource, int slotClass, bool testStock, Holds holds, HasStock hasStock)
{
    const auto slots = readAt<GameVector<SourceSlot>>(office, kOfficeSlots);
    const SourceSlot* const row = std::find_if(
        slots.begin, slots.end, [slotClass](const SourceSlot& slot) { return slot.slotClass == slotClass; });
    if (row == slots.end || !row->source || !holds(row->source, resource) ||
        (testStock && !hasStock(row->source, resource))) {
        return nullptr;
    }
    return row->source;
}

// True when an assigned office of the site has a truck of the resource and a source. The stock can be empty.
template <class Holds>
bool canSupply(const void* site, void* resource, const EnabledResource& entry, Holds holds)
{
    const auto offices = readAt<PointerVector>(site, kSiteOffices);
    for (void* const* office = offices.begin; office != offices.end; ++office) {
        if (!*office) {
            continue;
        }
        if (hasTruck(readAt<PointerVector>(*office, kOfficeVehicles), entry.truck) &&
            findSource(*office, resource, entry.slotClass, false, holds, [](void*, void*) { return true; })) {
            return true;
        }
    }
    return false;
}

// Removes the additional resources that an office can supply. Keeps the order and the storage.
template <class Predicate>
std::size_t eraseSuppliable(PointerVector* needs, const EnabledSet& set, Predicate suppliable)
{
    void** const end = std::remove_if(needs->begin, needs->end, [&](void* resource) {
        const EnabledResource* entry = enabledResource(resource, set);
        return entry && suppliable(resource, *entry);
    });
    const auto removed = static_cast<std::size_t>(needs->end - end);
    needs->end = end;
    return removed;
}

// True when the vector looks like the native material list.
inline bool isMaterialList(const PointerVector& materials)
{
    if (!materials.begin || static_cast<std::size_t>(materials.end - materials.begin) < kNativeMaterialCount) {
        return false;
    }
    const void* gravel = materials.begin[0];
    const void* steel = materials.begin[3];
    return gravel && steel && hasName(gravel, "gravel", sizeof("gravel")) && hasName(steel, "steel", sizeof("steel"));
}

// The enabled resources that are not after the native materials.
inline std::vector<const EnabledResource*> missingMaterials(const PointerVector& materials, const EnabledSet& set)
{
    std::vector<const EnabledResource*> missing;
    for (const EnabledResource& entry : set.all()) {
        const bool listed = std::any_of(materials.begin + kNativeMaterialCount, materials.end,
                                        [&](const void* resource) { return enabledResource(resource, set) == &entry; });
        if (!listed) {
            missing.push_back(&entry);
        }
    }
    return missing;
}

// The listed additional resources that a vehicle of the list can carry and that `carried` does not have.
inline std::vector<void*> carriedAdditions(const PointerVector& materials, const PointerVector& vehicles,
                                           const PointerVector& carried, const EnabledSet& set)
{
    std::vector<void*> additions;
    const auto count = static_cast<std::size_t>(materials.end - materials.begin);
    for (std::size_t i = kNativeMaterialCount; i < count; ++i) {
        void* const resource = materials.begin[i];
        const EnabledResource* entry = enabledResource(resource, set);
        if (entry && hasTruck(vehicles, entry->truck) && !contains(carried, resource)) {
            additions.push_back(resource);
        }
    }
    return additions;
}

} // namespace construction_resources
