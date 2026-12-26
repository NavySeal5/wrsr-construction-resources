// Tests for src/office_logic.h. Fake buffers have the shape of the game records.
#include "../src/office_logic.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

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

template <std::size_t Size>
struct Buffer {
    alignas(16) unsigned char bytes[Size]{};
    void* get() { return bytes; }
};

using Resource = Buffer<0x380>;
using Definition = Buffer<0x8660>;
using Vehicle = Buffer<0x1750>;
using Office = Buffer<0xF90>;
using Site = Buffer<0x898>;
using Building = Buffer<0x988>;
using StorageGroup = Buffer<kStorageGroupSize>;
static_assert(sizeof(StorageGroup) == kStorageGroupSize);

void SetClass(Resource& resource, int transportClass, float factor, bool secondary = false)
{
    const std::size_t block = kResourceClasses + transportClass * kClassBlockSize;
    writeAt(resource.get(), block, factor);
    writeAt<unsigned char>(resource.get(), block + kClassSecondary, secondary ? 1 : 0);
}

std::unique_ptr<Resource> MakeResource(const char* name, int transportClass, float factor = 1.0f,
                                       bool secondary = false)
{
    auto resource = std::make_unique<Resource>();
    std::memcpy(resource->get(), name, std::strlen(name) + 1);
    SetClass(*resource, transportClass, factor, secondary);
    return resource;
}

template <class T>
void SetVector(void* object, std::size_t offset, std::vector<T>& values)
{
    writeAt(object, offset,
            GameVector<T>{values.data(), values.data() + values.size(), values.data() + values.size()});
}

struct Truck {
    std::unique_ptr<Definition> definition = std::make_unique<Definition>();
    std::unique_ptr<Vehicle> vehicle = std::make_unique<Vehicle>();

    Truck(int transportClass, int type)
    {
        writeAt(definition->get(), kDefinitionClass, transportClass);
        writeAt(definition->get(), kDefinitionType, type);
        writeAt(vehicle->get(), kVehicleDefinition, definition->get());
    }
    void* get() { return vehicle->get(); }
};

// The set that the plugin makes from requests for these names.
EnabledSet MakeSet(std::initializer_list<const char*> names)
{
    Requests requests;
    for (const char* name : names) {
        requests.add(name, "test");
    }
    EnabledSet set;
    set.resolve(
        requests.ordered(),
        [](const char* name, ResourceInfo& info) {
            const std::string text = name;
            const int transportClass = text == "coal" ? 2 : text == "plastics" ? 0 : text == "slurry" ? 8 : 1;
            info = {};
            info.blocks[transportClass] = {1.0f, false};
            return true;
        },
        [](const char*, const char*, const char*) { ++failures; });
    return set;
}

void TestResources()
{
    const EnabledSet set = MakeSet({"aluminium"});
    const auto aluminium = MakeResource("aluminium", 1);
    CHECK(enabledResource(aluminium->get(), set) == &set.all()[0]);
    CHECK(enabledResource(nullptr, set) == nullptr);
    CHECK(enabledResource(MakeResource("steel", 1)->get(), set) == nullptr);
    CHECK(enabledResource(MakeResource("wood", 1)->get(), set) == nullptr);
    CHECK(enabledResource(MakeResource("aluminium2", 1)->get(), set) == nullptr);
    CHECK(enabledResource(aluminium->get(), EnabledSet{}) == nullptr);

    writeAt(aluminium->get(), kResourceTextId, 0x21E);
    const ResourceInfo info = readResourceInfo(aluminium->get());
    CHECK(info.textId == 0x21E && info.blocks[1].factor == 1.0f && !info.blocks[1].secondary);
    CHECK(info.blocks[0].factor == 0.0f);
}

void TestTrucks()
{
    CHECK(isRoadTruck(Truck(1, 0).get(), TruckType::Open));
    CHECK(!isRoadTruck(Truck(2, 0).get(), TruckType::Open));
    CHECK(isRoadTruck(Truck(2, 0).get(), TruckType::Dumper));
    CHECK(isRoadTruck(Truck(0, 0).get(), TruckType::Covered));
    CHECK(isRoadTruck(Truck(8, 0).get(), TruckType::Concrete));
    CHECK(!isRoadTruck(Truck(3, 0).get(), TruckType::None));
    CHECK(!isRoadTruck(Truck(1, 0xA).get(), TruckType::Open));
    CHECK(!isRoadTruck(Truck(1, 3).get(), TruckType::Open));
    CHECK(!isRoadTruck(Truck(1, 6).get(), TruckType::Open));
    CHECK(isRoadTruck(Truck(1, 7).get(), TruckType::Open));
    CHECK(!isRoadTruck(nullptr, TruckType::Open));
    Vehicle withoutDefinition;
    CHECK(!isRoadTruck(withoutDefinition.get(), TruckType::Open));
}

void TestSources()
{
    int workers = 0, wrong = 0, empty = 0, full = 0;
    std::vector<SourceSlot> slots = {{&workers, 0, 0}, {&full, 7, 0}, {nullptr, kAluminiumSlotClass, 0}};
    Office office;
    SetVector(office.get(), kOfficeSlots, slots);
    const auto holds = [&](void* source, void*) { return source != &wrong; };
    const auto stock = [&](void* source, void*) { return source == &full; };

    slots[2].source = &empty;
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, false, holds, stock) == &empty);
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, true, holds, stock) == nullptr);
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, false, [](void*, void*) { return false; }, stock) == nullptr);
    slots[2].source = &full;
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, true, holds, stock) == &full);
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, true, holds, [](void*, void*) { return false; }) == nullptr);
    slots[2].source = &wrong; // Does not hold.
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, false, holds, stock) == nullptr);
    Office noSlots;
    CHECK(findSource(noSlots.get(), nullptr, kAluminiumSlotClass, false, holds, stock) == nullptr);
}

void TestSourceRow()
{
    const EnabledSet set = MakeSet({"aluminium"});
    const EnabledResource& entry = set.all()[0];
    int chosen = 0, steel = 0;
    std::vector<SourceSlot> slots = {{&steel, kSteelSlotClass, 0}, {&chosen, kAluminiumSlotClass, 0}};
    Office office;
    SetVector(office.get(), kOfficeSlots, slots);
    const auto all = [](void*, void*) { return true; };
    const auto notChosen = [&](void* source, void*) { return source != &chosen; };

    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, false, all, all) == &chosen); // Not the steel source.
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, true, all, all) == &chosen);
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, true, all, notChosen) == nullptr); // No stock.
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, false, all, notChosen) == &chosen);
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, false, notChosen, all) == nullptr); // Does not hold.

    Truck open(1, 0);
    std::vector<void*> trucks = {open.get()};
    SetVector(office.get(), kOfficeVehicles, trucks);
    std::vector<void*> offices = {office.get()};
    Site site;
    SetVector(site.get(), kSiteOffices, offices);
    CHECK(canSupply(site.get(), nullptr, entry, all));
    CHECK(!canSupply(site.get(), nullptr, entry, notChosen));

    slots[1].source = nullptr; // An empty row. The steel source does not count.
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, false, all, all) == nullptr);
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, true, all, all) == nullptr);
    CHECK(!canSupply(site.get(), nullptr, entry, all));

    // A second office with a source in its row is enough.
    std::vector<SourceSlot> validSlots = {{&chosen, kAluminiumSlotClass, 0}};
    Office valid;
    SetVector(valid.get(), kOfficeSlots, validSlots);
    SetVector(valid.get(), kOfficeVehicles, trucks);
    offices.push_back(valid.get());
    SetVector(site.get(), kSiteOffices, offices);
    CHECK(canSupply(site.get(), nullptr, entry, all));
    offices.pop_back();
    SetVector(site.get(), kSiteOffices, offices);

    slots.pop_back(); // No row.
    SetVector(office.get(), kOfficeSlots, slots);
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, false, all, all) == nullptr);
    CHECK(findSource(office.get(), nullptr, kAluminiumSlotClass, true, all, all) == nullptr);
    CHECK(!canSupply(site.get(), nullptr, entry, all));
}

void TestNeedsRow()
{
    const EnabledSet set = MakeSet({"aluminium", "coal", "plastics"});
    const std::vector<int> all = {1001, slotClassFor("plastics"), slotClassFor("coal")};
    Definition definition;
    std::vector<SourceSlot> slots = {{nullptr, 0, 0}, {nullptr, kSteelSlotClass, 0}};
    const auto rows = [&](int type, int subtype) {
        writeAt(definition.get(), kDefinitionBuildingType, type);
        writeAt(definition.get(), kDefinitionSubtype, subtype);
        SetVector(definition.get(), kDefinitionSlots, slots);
        return missingSourceRows(definition.get(), set);
    };

    CHECK(rows(0xC, 0x1E) == all); // The fixed order.
    CHECK(rows(0x1C, 0x1E).empty()); // A rail office.
    CHECK(rows(0xC, 0).empty());     // Another subtype.
    CHECK(missingSourceRows(definition.get(), EnabledSet{}).empty());
    slots.push_back({nullptr, kAluminiumSlotClass, 0});
    CHECK((rows(0xC, 0x1E) == std::vector<int>{all[1], all[2]}));
    slots.push_back({nullptr, all[1], 0});
    slots.push_back({nullptr, all[2], 0});
    CHECK(rows(0xC, 0x1E).empty());
    slots = {{nullptr, 0, 0}, {nullptr, 2, 0}}; // No steel slot.
    CHECK(rows(0xC, 0x1E).empty());
    slots.clear();
    CHECK(rows(0xC, 0x1E).empty());
}

// The class sequences of a definition and of a loaded building.
bool Rebuild(std::initializer_list<int> wanted, std::initializer_list<int> loaded)
{
    std::vector<SourceSlot> first, second;
    for (const int slotClass : wanted) {
        first.push_back({nullptr, slotClass, 0});
    }
    for (const int slotClass : loaded) {
        second.push_back({nullptr, slotClass, 0});
    }
    Definition definition;
    SetVector(definition.get(), kDefinitionSlots, first);
    Office office; // An office is a building.
    writeAt(office.get(), kBuildingDefinition, definition.get());
    SetVector(office.get(), kOfficeSlots, second);
    return rowsNeedRebuild(office.get());
}

void TestLoadedRows()
{
    const int wood = slotClassFor("wood");
    const int coal = slotClassFor("coal");
    CHECK(!Rebuild({0, 1, 1001, wood}, {0, 1, 1001, wood})); // The same.
    CHECK(Rebuild({0, 1, wood}, {0, 1, coal}));              // Another set with the same count.
    CHECK(Rebuild({0, 1, 1001}, {0, 1, wood}));
    CHECK(Rebuild({0, 1, 2}, {0, 1, wood})); // Only the loaded list has an additional class.
    CHECK(Rebuild({0, 1, wood}, {0, 1, 2})); // Only the definition has one.
    CHECK(Rebuild({0, wood, coal}, {0, coal, wood}));
    CHECK(!Rebuild({0, 1, wood}, {0, 1}));       // Another count: the game does this.
    CHECK(!Rebuild({0, 1}, {0, 1, wood}));
    CHECK(!Rebuild({0, 1, 2}, {0, 2, 1}));       // Only native classes: the native result.
    CHECK(!Rebuild({0, 1, 5}, {0, 1, 7}));
    CHECK(!Rebuild({}, {}));
    Office withoutDefinition;
    CHECK(!rowsNeedRebuild(withoutDefinition.get()));
}

// One office with the three truck types and one row for each resource.
void TestSeparateRows()
{
    const EnabledSet set = MakeSet({"wood", "plastics", "coal", "slurry"});
    int woodSource = 0, plasticSource = 0, coalSource = 0;
    std::vector<SourceSlot> slots = {{&plasticSource, slotClassFor("plastics"), 0},
                                     {&coalSource, slotClassFor("coal"), 0},
                                     {&woodSource, slotClassFor("wood"), 0}};
    Truck covered(0, 0), open(1, 0), dumper(2, 0);
    std::vector<void*> vehicles = {dumper.get(), covered.get(), open.get()};
    Office office;
    SetVector(office.get(), kOfficeSlots, slots);
    SetVector(office.get(), kOfficeVehicles, vehicles);
    std::vector<void*> offices = {office.get()};
    Site site;
    SetVector(site.get(), kSiteOffices, offices);
    const auto wood = MakeResource("wood", 1);
    const auto plastics = MakeResource("plastics", 0);
    const auto coal = MakeResource("coal", 2);
    const auto slurry = MakeResource("slurry", 8);
    const auto all = [](void*, void*) { return true; };
    const auto source = [&](const std::unique_ptr<Resource>& resource) {
        const EnabledResource* entry = enabledResource(resource->get(), set);
        return findSource(office.get(), resource->get(), entry->slotClass, true, all, all);
    };
    const auto supplied = [&](const std::unique_ptr<Resource>& resource) {
        return canSupply(site.get(), resource->get(), *enabledResource(resource->get(), set), all);
    };

    CHECK(source(wood) == &woodSource);
    CHECK(source(plastics) == &plasticSource);
    CHECK(source(coal) == &coalSource);
    CHECK(source(slurry) == nullptr); // No row. The other sources do not count.
    CHECK(supplied(wood) && supplied(plastics) && supplied(coal) && !supplied(slurry));
    slots[2].source = nullptr;
    CHECK(source(wood) == nullptr && !supplied(wood));
    CHECK(source(plastics) == &plasticSource && supplied(coal));

    const PointerVector list{vehicles.data(), vehicles.data() + 3, vehicles.data() + 3};
    CHECK((trucksOfType(list, TruckType::Covered) == std::vector<void*>{covered.get()}));
    CHECK((trucksOfType(list, TruckType::Open) == std::vector<void*>{open.get()}));
    CHECK((trucksOfType(list, TruckType::Dumper) == std::vector<void*>{dumper.get()}));
    CHECK(trucksOfType(list, TruckType::Concrete).empty());

    // Only the truck of the resource counts.
    vehicles = {covered.get(), open.get()};
    SetVector(office.get(), kOfficeVehicles, vehicles);
    CHECK(!supplied(coal) && supplied(plastics));
}

void TestSupply()
{
    int storage = 0;
    std::vector<SourceSlot> slots = {{&storage, kAluminiumSlotClass, 0}};
    Truck dumper(2, 0);
    Truck open(1, 0);
    std::vector<void*> dumpers = {dumper.get()};
    std::vector<void*> trucks = {nullptr, open.get()};
    Office withoutTruck;
    SetVector(withoutTruck.get(), kOfficeSlots, slots);
    SetVector(withoutTruck.get(), kOfficeVehicles, dumpers);
    Office complete;
    SetVector(complete.get(), kOfficeSlots, slots);
    SetVector(complete.get(), kOfficeVehicles, trucks);
    const auto holds = [](void*, void*) { return true; };
    const EnabledSet set = MakeSet({"aluminium"});
    const EnabledResource& entry = set.all()[0];

    Site site;
    CHECK(!canSupply(site.get(), nullptr, entry, holds));
    std::vector<void*> offices = {nullptr, withoutTruck.get()};
    SetVector(site.get(), kSiteOffices, offices);
    CHECK(!canSupply(site.get(), nullptr, entry, holds));
    offices.push_back(complete.get());
    SetVector(site.get(), kSiteOffices, offices);
    CHECK(canSupply(site.get(), nullptr, entry, holds));
    CHECK(!canSupply(site.get(), nullptr, entry, [](void*, void*) { return false; }));
}

void TestErase()
{
    const EnabledSet set = MakeSet({"aluminium", "coal"});
    const auto aluminium = MakeResource("aluminium", 1);
    const auto coal = MakeResource("coal", 2);
    const auto steel = MakeResource("steel", 1);
    const auto wood = MakeResource("wood", 1);
    const auto yes = [](void*, const EnabledResource&) { return true; };
    const auto no = [](void*, const EnabledResource&) { return false; };

    std::vector<void*> values = {steel->get(), aluminium->get(), nullptr, wood->get()};
    PointerVector needs{values.data(), values.data() + values.size(), values.data() + values.size()};
    CHECK(eraseSuppliable(&needs, set, no) == 0);
    CHECK(needs.end == values.data() + 4);
    CHECK(eraseSuppliable(&needs, set, yes) == 1);
    CHECK(needs.begin == values.data() && needs.end == values.data() + 3);
    CHECK(needs.capacity == values.data() + 4);
    CHECK(values[0] == steel->get() && values[1] == nullptr && values[2] == wood->get());

    std::vector<void*> both = {aluminium->get(), coal->get()};
    PointerVector last{both.data(), both.data() + 2, both.data() + 2};
    CHECK(eraseSuppliable(&last, set, [](void*, const EnabledResource& entry) {
              return entry.truck == TruckType::Dumper;
          }) == 1);
    CHECK(last.end == both.data() + 1 && both[0] == aluminium->get());
    CHECK(eraseSuppliable(&last, set, yes) == 1);
    CHECK(last.begin == last.end);
}

void TestList()
{
    const EnabledSet set = MakeSet({"aluminium", "coal"});
    const auto aluminium = MakeResource("aluminium", 1);
    const auto coal = MakeResource("coal", 2);
    const auto gravel = MakeResource("gravel", 2);
    const auto steel = MakeResource("steel", 1);
    std::vector<void*> values(9, nullptr);
    values[0] = gravel->get();
    values[3] = steel->get();
    const auto list = [&] {
        return PointerVector{values.data(), values.data() + values.size(), values.data() + values.size()};
    };
    const auto missing = [&] { return missingMaterials(list(), set); };
    const std::vector<const EnabledResource*> both = {&set.all()[0], &set.all()[1]};

    CHECK(isMaterialList(list()));
    CHECK(!isMaterialList(PointerVector{}));
    CHECK(missing() == both);
    values[5] = aluminium->get();
    CHECK(missing() == both); // Only a position after the native materials counts.
    values.push_back(coal->get());
    CHECK(missing() == std::vector<const EnabledResource*>{&set.all()[0]});
    values.push_back(aluminium->get());
    CHECK(missing().empty());
    CHECK(missingMaterials(list(), EnabledSet{}).empty());
    values[3] = gravel->get();
    CHECK(!isMaterialList(list()));
    values[3] = steel->get();
    values[0] = nullptr;
    CHECK(!isMaterialList(list()));
    values[0] = gravel->get();
    values.resize(8);
    CHECK(!isMaterialList(list()));
}

struct StorageEntry {
    const void* resource;
    std::uint64_t other;
};

void TestStorages()
{
    int wanted = 0, other = 0;
    std::vector<StorageEntry> miss = {{&other, 0}};
    std::vector<StorageEntry> hit = {{&other, 0}, {&wanted, 0}};
    std::vector<StorageGroup> groups(1);
    Building building;
    const auto set = [&] { SetVector(building.get(), kBuildingStorages, groups); };

    CHECK(!listsResource(building.get(), &wanted)); // No groups.
    set();
    CHECK(!listsResource(building.get(), &wanted)); // A group without entries.
    SetVector(groups[0].get(), kStorageEntries, hit);
    CHECK(listsResource(building.get(), &wanted));
    CHECK(!listsResource(nullptr, &wanted));
    CHECK(!listsResource(building.get(), nullptr));
    SetVector(groups[0].get(), kStorageEntries, miss);
    CHECK(!listsResource(building.get(), &wanted));

    SetVector(groups[0].get(), kStorageEntries, hit);
    writeAt<std::uint8_t>(groups[0].get(), kStorageFlag, 1);
    CHECK(!listsResource(building.get(), &wanted));
    writeAt<std::uint8_t>(groups[0].get(), kStorageFlag, 0);
    writeAt(groups[0].get(), kStorageClass, kWasteClass);
    CHECK(!listsResource(building.get(), &wanted));

    groups.emplace_back(); // The first group stays a waste group.
    SetVector(groups[1].get(), kStorageEntries, hit);
    set();
    CHECK(listsResource(building.get(), &wanted));
}

void TestCarried()
{
    const EnabledSet set = MakeSet({"wood", "plastics", "coal"});
    const auto wood = MakeResource("wood", 1);
    const auto plastics = MakeResource("plastics", 0);
    const auto coal = MakeResource("coal", 2);
    const auto steel = MakeResource("steel", 1);
    std::vector<void*> materials(9, nullptr);
    materials[5] = wood->get(); // A native position does not count.
    materials.insert(materials.end(), {plastics->get(), coal->get(), steel->get(), wood->get()});
    const auto view = [](std::vector<void*>& values) {
        return PointerVector{values.data(), values.data() + values.size(), values.data() + values.size()};
    };
    Truck covered(0, 0), open(1, 0), dumper(2, 0), helicopter(2, 0xA);
    std::vector<void*> vehicles = {open.get(), nullptr, covered.get(), helicopter.get()};
    std::vector<void*> carried = {steel->get()};
    const auto additions = [&] { return carriedAdditions(view(materials), view(vehicles), view(carried), set); };

    CHECK((additions() == std::vector<void*>{plastics->get(), wood->get()}));
    vehicles.push_back(dumper.get());
    CHECK((additions() == std::vector<void*>{plastics->get(), coal->get(), wood->get()}));
    carried.push_back(coal->get());
    CHECK((additions() == std::vector<void*>{plastics->get(), wood->get()}));
    vehicles = {helicopter.get()};
    CHECK(additions().empty());
    CHECK(carriedAdditions(PointerVector{}, PointerVector{}, PointerVector{}, set).empty());

    CHECK(contains(view(materials), steel->get()));
    CHECK(!contains(view(materials), &carried));
    CHECK(!contains(PointerVector{}, steel->get()));

    Truck second(1, 0);
    vehicles = {open.get(), dumper.get(), nullptr, helicopter.get(), second.get()};
    CHECK((trucksOfType(view(vehicles), TruckType::Open) == std::vector<void*>{open.get(), second.get()}));
    CHECK(trucksOfType(PointerVector{}, TruckType::Open).empty());
}

} // namespace

int main()
{
    TestResources();
    TestTrucks();
    TestSources();
    TestSourceRow();
    TestNeedsRow();
    TestLoadedRows();
    TestSeparateRows();
    TestSupply();
    TestErase();
    TestList();
    TestStorages();
    TestCarried();
    return failures == 0 ? 0 : 1;
}
