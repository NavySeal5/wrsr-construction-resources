// Rules of the construction office on game memory. No Windows code and no game calls: the callers give
// the pointers and the game functions, so the tests can use fake buffers.
#pragma once

#include "resource_rules.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <vector>

namespace construction_resources {

// The first additional resource.
constexpr char kResource[] = "aluminium";

// Offsets in the game 1.2.0.9.
constexpr std::size_t kWorldMaterials = 0xC338;     // vector of Resource*
constexpr std::size_t kResourceName = 0x0;          // inline characters
constexpr std::size_t kResourceClasses = 0xCC;      // transport class blocks
constexpr std::size_t kClassBlockSize = 0x20;
constexpr std::size_t kClassSecondary = 0x1C;       // one byte in a class block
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

inline bool isAdditionalResource(const void* resource)
{
    return resource && hasName(resource, kResource, sizeof(kResource)) &&
        additionalTruck(kResource, readBlocks(resource)) == TruckType::Open;
}

// An open truck on the road. Rail vehicles (types 3 to 6) and helicopters (type A) are out of scope.
inline bool isOpenTruck(const void* vehicle)
{
    if (!vehicle) {
        return false;
    }
    const void* definition = readAt<const void*>(vehicle, kVehicleDefinition);
    if (!definition || fromClass(readAt<int>(definition, kDefinitionClass)) != TruckType::Open) {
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

// The open trucks of a vehicle list, in the same order.
inline std::vector<void*> openTrucks(const PointerVector& vehicles)
{
    std::vector<void*> trucks;
    std::copy_if(vehicles.begin, vehicles.end, std::back_inserter(trucks),
                 [](const void* vehicle) { return isOpenTruck(vehicle); });
    return trucks;
}

// The first assigned source that can supply the resource. The stock test, the score and the dispatch
// all use this function.
template <class Holds, class HasStock>
void* findSource(const void* office, void* resource, bool testStock, Holds holds, HasStock hasStock)
{
    const auto slots = readAt<GameVector<SourceSlot>>(office, kOfficeSlots);
    for (const SourceSlot* slot = slots.begin; slot != slots.end; ++slot) {
        if (slot->source && slot->slotClass != 0 && holds(slot->source, resource) &&
            (!testStock || hasStock(slot->source, resource))) {
            return slot->source;
        }
    }
    return nullptr;
}

// True when an assigned office of the site has an open truck and a source. The stock can be empty.
template <class Holds>
bool canSupply(const void* site, void* resource, Holds holds)
{
    const auto offices = readAt<PointerVector>(site, kSiteOffices);
    for (void* const* office = offices.begin; office != offices.end; ++office) {
        if (!*office) {
            continue;
        }
        const auto vehicles = readAt<PointerVector>(*office, kOfficeVehicles);
        if (std::any_of(vehicles.begin, vehicles.end, [](const void* vehicle) { return isOpenTruck(vehicle); }) &&
            findSource(*office, resource, false, holds, [](void*, void*) { return true; })) {
            return true;
        }
    }
    return false;
}

// Removes the additional resources that an office can supply. Keeps the order and the storage.
template <class Predicate>
std::size_t eraseSuppliable(PointerVector* needs, Predicate suppliable)
{
    void** const end = std::remove_if(needs->begin, needs->end, [&](void* resource) {
        return isAdditionalResource(resource) && suppliable(resource);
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

// The additional resource after the native materials, or nullptr.
inline void* listedResource(const PointerVector& materials)
{
    const auto count = static_cast<std::size_t>(materials.end - materials.begin);
    if (count <= kNativeMaterialCount) {
        return nullptr;
    }
    void** const found = std::find_if(materials.begin + kNativeMaterialCount, materials.end,
                                      [](const void* resource) { return isAdditionalResource(resource); });
    return found != materials.end ? *found : nullptr;
}

inline bool isListed(const PointerVector& materials)
{
    return listedResource(materials) != nullptr;
}

} // namespace construction_resources
