// Tests for src/source_row.asm. The thunks in source_row_thunks.asm enter the stubs.
#include "../src/office_logic.h"
#include "../src/source_row.h"

#include <intrin.h>

#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <vector>

namespace {

struct TextResult {
    int edx, ebx, ecx, kept;
};
struct ClickResult {
    int target, eax;
};
struct LoadResult {
    std::uint64_t rax, rcx, rbx, rdx, r8, r9, r10, r11;
    std::uint32_t xmm[6][4];
};
enum Target { Native = 1, Class16, Class17, Accept, Reject };

int failures = 0;
bool accepts = false;
int calls = 0;
void* seenWorld = nullptr;
void* seenBuilding = nullptr;
int seenClass = 0;
bool aligned = false;
int differCalls = 0;

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            std::printf("line %d: check failed: %s\n", __LINE__, #condition); \
            ++failures;                                                   \
        }                                                                 \
    } while (false)

} // namespace

extern "C" {
void runTextStub(int slotClass, TextResult* out);
void runClickStub(int slotClass, void* world, void* building, ClickResult* out);
void runLoadStub(void* building, std::size_t count, LoadResult* out);
void textResumeTarget();
void clickNativeTarget();
void clickClass16Target();
void clickClass17Target();
void clickAcceptTarget();
void clickRejectTarget();
void loadResumeTarget();
void clobberVolatiles();

bool acceptsSourceRow(void* world, void* building, int slotClass) noexcept
{
    ++calls;
    seenWorld = world;
    seenBuilding = building;
    seenClass = slotClass;
    aligned = reinterpret_cast<std::uintptr_t>(_AddressOfReturnAddress()) % 16 == 8;
    return accepts;
}

bool sourceRowsDiffer(const void* building) noexcept
{
    ++differCalls;
    seenBuilding = const_cast<void*>(building);
    aligned = reinterpret_cast<std::uintptr_t>(_AddressOfReturnAddress()) % 16 == 8;
    const bool differ = construction_resources::rowsNeedRebuild(building);
    clobberVolatiles();
    return differ;
}
}

namespace {

void TestText()
{
    constexpr int kept = 0xA1 + 0x81 + 0x91 + 0x101 + 0x111;
    for (const int slotClass : {1, 5, 0x1D, 1000}) {
        TextResult text{};
        runTextStub(slotClass, &text);
        CHECK(text.edx == slotClass + 0x604);
        CHECK(text.ebx == slotClass + 0x618);
        CHECK(text.ecx == slotClass);
        CHECK(text.kept == kept);
    }
    const auto row = [&](int slotClass, int textId, int buildingText) {
        TextResult text{};
        runTextStub(slotClass, &text);
        CHECK(text.edx == textId && text.ebx == buildingText && text.ecx == 1);
        CHECK(text.kept == kept);
    };
    row(1001, 0x5F4, 0x5F4); // No entry: "nothing assigned".
    sourceRowTexts[0] = {1001, 0x21E, 0x619, 0};
    sourceRowTexts[1] = {0x44B4E968, 1234, 0x61D, 0};
    sourceRowTexts[2] = {0x7439B3DA, 0x12345, 0x61A, 0};
    sourceRowTextCount = 3;
    row(1001, 0x21E, 0x619);
    row(0x44B4E968, 1234, 0x61D);
    row(0x7439B3DA, 0x12345, 0x61A);
    row(0x40000000, 0x5F4, 0x5F4);
}

void TestClick()
{
    int world = 0, building = 0;
    const auto click = [&](int slotClass) {
        ClickResult result{};
        runClickStub(slotClass, &world, &building, &result);
        return result;
    };
    CHECK(click(0x16).target == Class16);
    CHECK(click(0x17).target == Class17);
    CHECK(click(0x18).target == Native && click(0x18).eax == 0);
    CHECK(click(0x1C).target == Native && click(0x1C).eax == 4);
    CHECK(click(1000).target == Native);
    CHECK(calls == 0);

    accepts = true;
    CHECK(click(1001).target == Accept);
    CHECK(calls == 1 && seenWorld == &world && seenBuilding == &building && seenClass == 1001 && aligned);
    CHECK(click(0x44B4E968).target == Accept);
    CHECK(seenClass == 0x44B4E968);
    accepts = false;
    CHECK(click(1001).target == Reject);
    CHECK(click(0x40000000).target == Reject);
    CHECK(calls == 4);
}

void TestLoad()
{
    using namespace construction_resources;
    std::vector<SourceSlot> wanted = {{nullptr, 0, 0}, {nullptr, 1001, 0}};
    std::vector<SourceSlot> loaded = wanted;
    std::vector<unsigned char> definition(0x400), building(0xF90);
    const auto set = [](std::vector<unsigned char>& object, std::size_t offset, std::vector<SourceSlot>& slots) {
        writeAt(object.data(), offset, GameVector<SourceSlot>{slots.data(), slots.data() + slots.size(),
                                                              slots.data() + slots.size()});
    };
    writeAt(building.data(), 0x318, definition.data());

    const auto run = [&](std::size_t count) {
        set(definition, kDefinitionSlots, wanted);
        set(building, kOfficeSlots, loaded);
        LoadResult result{};
        runLoadStub(building.data(), count, &result);
        // The stolen instructions.
        CHECK(result.rbx == reinterpret_cast<std::uintptr_t>(building.data() + kOfficeSlots));
        // All other registers stay.
        CHECK(result.rcx == count && result.rdx == 0xD1 && result.r8 == 0x81 && result.r9 == 0x91);
        CHECK(result.r10 == 0x101 && result.r11 == 0x111);
        for (std::uint32_t i = 0; i < 6; ++i) {
            for (const std::uint32_t lane : result.xmm[i]) {
                CHECK(lane == 0xA0 + i);
            }
        }
        return result;
    };

    CHECK(run(2).rax == 2); // Equal lists: the game keeps the loaded list.
    CHECK(differCalls == 1 && aligned && seenBuilding == building.data());
    loaded[1].slotClass = 0x44B4E968;
    const LoadResult rebuild = run(2);
    CHECK(rebuild.rax != rebuild.rcx);
    CHECK(differCalls == 2);
    loaded[1].slotClass = 5;
    wanted[1].slotClass = 7;
    CHECK(run(2).rax == 2); // Native classes only.
    CHECK(differCalls == 3);
    loaded.push_back({nullptr, 1001, 0});
    CHECK(run(2).rax == 3); // Another count: the native result, without a call.
    CHECK(differCalls == 3);
}

} // namespace

int main()
{
    sourceRowTextResume = reinterpret_cast<void*>(&textResumeTarget);
    sourceRowClickNative = reinterpret_cast<void*>(&clickNativeTarget);
    sourceRowClickClass16 = reinterpret_cast<void*>(&clickClass16Target);
    sourceRowClickClass17 = reinterpret_cast<void*>(&clickClass17Target);
    sourceRowClickAccept = reinterpret_cast<void*>(&clickAcceptTarget);
    sourceRowClickReject = reinterpret_cast<void*>(&clickRejectTarget);
    sourceRowLoadResume = reinterpret_cast<void*>(&loadResumeTarget);
    TestText();
    TestClick();
    TestLoad();
    return failures == 0 ? 0 : 1;
}
