// Pure rules for the resources that a construction office can carry. No Windows or game code.
#pragma once

#include <cmath>
#include <span>
#include <string_view>

namespace construction_resources {

constexpr int kTransportClassCount = 20;

// The part of a transport class block in a resource record that the rules use.
struct TransportBlock {
    float factor;      // Capacity factor. More than 0 when a truck of this class can carry the resource.
    bool secondary;    // Set for a secondary class, for example livestock in covered trucks.
};

enum class TruckType { None, Covered, Open, Dumper, Concrete };

using TransportBlocks = std::span<const TransportBlock, kTransportClassCount>;

constexpr TruckType fromClass(int transportClass)
{
    switch (transportClass) {
    case 0: return TruckType::Covered;
    case 1: return TruckType::Open;
    case 2: return TruckType::Dumper;
    case 8: return TruckType::Concrete;
    default: return TruckType::None;
    }
}

// The construction office already handles these names.
constexpr bool isNativeConstructionResource(std::string_view name)
{
    for (const std::string_view native : {"workers", "gravel", "asphalt", "concrete", "steel", "bricks", "boards",
                                          "prefabpanels", "mcomponents", "ecomponents"}) {
        if (name == native) {
            return true;
        }
    }
    return false;
}

// The first usable truck type. Waste goes only with covered and open trucks: the office moves waste
// for dumpers from demolitions.
inline TruckType supportedTruck(TransportBlocks blocks)
{
    const auto usable = [&](int transportClass) {
        const TransportBlock& block = blocks[transportClass];
        return std::isfinite(block.factor) && block.factor > 0.0f && !block.secondary;
    };
    for (const int transportClass : {0, 1, 2, 8}) {
        if (!usable(transportClass)) {
            continue;
        }
        const TruckType truck = fromClass(transportClass);
        if (usable(0x11) && truck != TruckType::Covered && truck != TruckType::Open) {
            return TruckType::None;
        }
        return truck;
    }
    return TruckType::None;
}

// The truck type for a resource that the plugin must add to the office.
inline TruckType additionalTruck(std::string_view name, TransportBlocks blocks)
{
    if (name.empty() || isNativeConstructionResource(name)) {
        return TruckType::None;
    }
    return supportedTruck(blocks);
}

} // namespace construction_resources
