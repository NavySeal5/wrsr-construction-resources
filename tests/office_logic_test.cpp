// Tests for src/office_logic.h. Fake buffers have the shape of the game records.
#include "../src/office_logic.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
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

void TestResources()
{
    const auto aluminium = MakeResource("aluminium", 1);
    CHECK(isAdditionalResource(aluminium->get()));
    CHECK(!isAdditionalResource(nullptr));
    CHECK(!isAdditionalResource(MakeResource("steel", 1)->get()));
    CHECK(!isAdditionalResource(MakeResource("wood", 1)->get()));
    CHECK(!isAdditionalResource(MakeResource("aluminium2", 1)->get()));
    CHECK(!isAdditionalResource(MakeResource("aluminium", 1, 1.0f, true)->get()));
    CHECK(!isAdditionalResource(MakeResource("aluminium", 1, 0.0f)->get()));
    CHECK(!isAdditionalResource(MakeResource("aluminium", 2)->get()));
}

void TestTrucks()
{
    CHECK(isOpenTruck(Truck(1, 0).get()));
    CHECK(!isOpenTruck(Truck(2, 0).get()));
    CHECK(!isOpenTruck(Truck(1, 0xA).get()));
    CHECK(!isOpenTruck(Truck(1, 3).get()));
    CHECK(!isOpenTruck(Truck(1, 6).get()));
    CHECK(isOpenTruck(Truck(1, 7).get()));
    CHECK(!isOpenTruck(nullptr));
    Vehicle withoutDefinition;
    CHECK(!isOpenTruck(withoutDefinition.get()));
}

void TestSources()
{
    int workers = 0, wrong = 0, empty = 0, full = 0;
    std::vector<SourceSlot> slots = {
        {nullptr, 1, 0}, {&workers, 0, 0}, {&wrong, 2, 0}, {&empty, 1, 0}, {&full, 7, 0}};
    Office office;
    SetVector(office.get(), kOfficeSlots, slots);
    const auto holds = [&](void* source, void*) { return source != &wrong; };
    const auto stock = [&](void* source, void*) { return source == &full; };

    CHECK(findSource(office.get(), nullptr, false, holds, stock) == &empty);
    CHECK(findSource(office.get(), nullptr, true, holds, stock) == &full);
    CHECK(findSource(office.get(), nullptr, false, [](void*, void*) { return false; }, stock) == nullptr);
    CHECK(findSource(office.get(), nullptr, true, holds, [](void*, void*) { return false; }) == nullptr);
    Office noSlots;
    CHECK(findSource(noSlots.get(), nullptr, false, holds, stock) == nullptr);
}

void TestSupply()
{
    int storage = 0;
    std::vector<SourceSlot> slots = {{&storage, 1, 0}};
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

    Site site;
    CHECK(!canSupply(site.get(), nullptr, holds));
    std::vector<void*> offices = {nullptr, withoutTruck.get()};
    SetVector(site.get(), kSiteOffices, offices);
    CHECK(!canSupply(site.get(), nullptr, holds));
    offices.push_back(complete.get());
    SetVector(site.get(), kSiteOffices, offices);
    CHECK(canSupply(site.get(), nullptr, holds));
    CHECK(!canSupply(site.get(), nullptr, [](void*, void*) { return false; }));
}

void TestErase()
{
    const auto aluminium = MakeResource("aluminium", 1);
    const auto steel = MakeResource("steel", 1);
    const auto wood = MakeResource("wood", 1);
    const auto yes = [](void*) { return true; };
    const auto no = [](void*) { return false; };

    std::vector<void*> values = {steel->get(), aluminium->get(), nullptr, wood->get()};
    PointerVector needs{values.data(), values.data() + values.size(), values.data() + values.size()};
    CHECK(eraseSuppliable(&needs, no) == 0);
    CHECK(needs.end == values.data() + 4);
    CHECK(eraseSuppliable(&needs, yes) == 1);
    CHECK(needs.begin == values.data() && needs.end == values.data() + 3);
    CHECK(needs.capacity == values.data() + 4);
    CHECK(values[0] == steel->get() && values[1] == nullptr && values[2] == wood->get());

    std::vector<void*> only = {aluminium->get()};
    PointerVector last{only.data(), only.data() + 1, only.data() + 1};
    CHECK(eraseSuppliable(&last, yes) == 1);
    CHECK(last.begin == last.end);
}

void TestList()
{
    const auto aluminium = MakeResource("aluminium", 1);
    const auto gravel = MakeResource("gravel", 2);
    const auto steel = MakeResource("steel", 1);
    std::vector<void*> values(9, nullptr);
    values[0] = gravel->get();
    values[3] = steel->get();
    const auto list = [&] {
        return PointerVector{values.data(), values.data() + values.size(), values.data() + values.size()};
    };

    CHECK(isMaterialList(list()));
    CHECK(!isListed(list()));
    CHECK(!isMaterialList(PointerVector{}));
    CHECK(!isListed(PointerVector{}));
    values[5] = aluminium->get();
    CHECK(!isListed(list())); // Only a position after the native materials counts.
    values.push_back(aluminium->get());
    CHECK(isListed(list()));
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
    const auto aluminium = MakeResource("aluminium", 1);
    const auto steel = MakeResource("steel", 1);
    std::vector<void*> values(9, nullptr);
    const auto list = [&] {
        return PointerVector{values.data(), values.data() + values.size(), values.data() + values.size()};
    };

    CHECK(listedResource(PointerVector{}) == nullptr);
    values[5] = aluminium->get();
    CHECK(listedResource(list()) == nullptr);
    values.push_back(steel->get());
    CHECK(listedResource(list()) == nullptr);
    values.push_back(aluminium->get());
    CHECK(listedResource(list()) == aluminium->get());

    CHECK(contains(list(), steel->get()));
    CHECK(!contains(list(), &values));
    CHECK(!contains(PointerVector{}, steel->get()));

    Truck first(1, 0), dumper(2, 0), helicopter(1, 0xA), second(1, 0);
    values = {first.get(), dumper.get(), nullptr, helicopter.get(), second.get()};
    CHECK((openTrucks(list()) == std::vector<void*>{first.get(), second.get()}));
    values = {dumper.get(), nullptr};
    CHECK(openTrucks(list()).empty());
    CHECK(openTrucks(PointerVector{}).empty());
}

} // namespace

int main()
{
    TestResources();
    TestTrucks();
    TestSources();
    TestSupply();
    TestErase();
    TestList();
    TestStorages();
    TestCarried();
    return failures == 0 ? 0 : 1;
}
