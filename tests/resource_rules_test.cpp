// Tests for src/resource_rules.h. The factors come from the resource table of the game.
// Class numbers in this file are decimal. Class 17 (hexadecimal 11) is waste.
#include "../src/resource_rules.h"

#include <array>
#include <cstdio>
#include <initializer_list>
#include <limits>

using namespace construction_resources;

namespace {

int failures = 0;

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            std::printf("line %d: check failed: %s\n", __LINE__, #condition); \
            ++failures;                                                   \
        }                                                                 \
    } while (false)

struct Entry {
    int transportClass;
    float factor;
    bool secondary = false;
};

std::array<TransportBlock, kTransportClassCount> Blocks(std::initializer_list<Entry> entries)
{
    std::array<TransportBlock, kTransportClassCount> blocks{};
    for (const Entry& entry : entries) {
        blocks[entry.transportClass] = {entry.factor, entry.secondary};
    }
    return blocks;
}

} // namespace

int main()
{
    CHECK(fromClass(0) == TruckType::Covered);
    CHECK(fromClass(1) == TruckType::Open);
    CHECK(fromClass(2) == TruckType::Dumper);
    CHECK(fromClass(8) == TruckType::Concrete);
    CHECK(fromClass(3) == TruckType::None);
    CHECK(fromClass(-1) == TruckType::None);

    for (const char* name : {"workers", "gravel", "asphalt", "concrete", "steel", "bricks", "boards",
                             "prefabpanels", "mcomponents", "ecomponents"}) {
        CHECK(isNativeConstructionResource(name));
    }
    CHECK(!isNativeConstructionResource("aluminium"));

    CHECK(additionalTruck("aluminium", Blocks({{1, 1.0f}, {11, 1.0f}})) == TruckType::Open);
    CHECK(additionalTruck("plastics", Blocks({{0, 0.25f}, {11, 0.25f}})) == TruckType::Covered);
    CHECK(additionalTruck("coal", Blocks({{2, 1.0f}})) == TruckType::Dumper);

    const auto steel = Blocks({{1, 1.0f}});
    CHECK(additionalTruck("steel", steel) == TruckType::None);
    CHECK(supportedTruck(steel) == TruckType::Open);
    CHECK(supportedTruck(Blocks({{8, 1.0f}})) == TruckType::Concrete);

    CHECK(additionalTruck("livestock", Blocks({{6, 0.75f}, {11, 0.35f, true}, {0, 0.35f, true}})) == TruckType::None);
    CHECK(additionalTruck("cement", Blocks({{4, 1.0f}, {11, 0.45f, true}})) == TruckType::None);
    CHECK(additionalTruck("waste_steel", Blocks({{17, 1.0f}, {2, 0.6f}})) == TruckType::None);
    CHECK(additionalTruck("oil", Blocks({{3, 1.0f}})) == TruckType::None);

    for (const float factor : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                               -1.0f, 0.0f}) {
        CHECK(supportedTruck(Blocks({{1, factor}})) == TruckType::None);
    }
    CHECK(additionalTruck("", steel) == TruckType::None);

    return failures == 0 ? 0 : 1;
}
