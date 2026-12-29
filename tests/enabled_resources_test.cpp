// Test explicit requests and costs from building files.
#include "../src/building_costs.h"
#include "../src/enabled_resources.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <map>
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

ResourceInfo Info(int transportClass, int textId = 0)
{
    ResourceInfo info{{}, textId};
    info.blocks[transportClass] = {1.0f, false};
    return info;
}

std::vector<std::string> Names(const Requests& requests)
{
    std::vector<std::string> names;
    for (const Request& request : requests.ordered()) {
        names.push_back(request.name);
    }
    return names;
}

void TestSlotClasses()
{
    // These values are in saves. They must never change.
    CHECK(slotClassFor("aluminium") == 1001);
    CHECK(slotClassFor("wood") == 0x44B4E968);
    CHECK(slotClassFor("yellowcake") == 0x41FE1CB5);
    CHECK(slotClassFor("waste_plastic") == 0x43EE4012);
    CHECK(slotClassFor("plastics") == 0x7A0F20F0);
    CHECK(slotClassFor("eletronics") == 0x7DC17851);
    CHECK(slotClassFor("coal") == 0x7439B3DA);
    CHECK(slotClassFor("a") == 0x640C292C);
    CHECK(isAdditionalSlotClass(1001));
    CHECK(isAdditionalSlotClass(0x40000000));
    CHECK(isAdditionalSlotClass(0x7FFFFFFF));
    for (const int native : {-1, 0, 1, 0x1D, 1000, 1002, 0x3FFFFFFF}) {
        CHECK(!isAdditionalSlotClass(native));
    }
}

void TestNames()
{
    CHECK(validResourceName("a"));
    CHECK(validResourceName("Mod_1.x-y"));
    CHECK(validResourceName("1234567890123456789012345678901"));   // 31
    CHECK(!validResourceName("12345678901234567890123456789012")); // 32
    CHECK(!validResourceName(""));
    CHECK(!validResourceName("two words"));
    CHECK(!validResourceName("a,b"));
    CHECK(!validResourceName("a\xC3\xA4"));
}

void TestRequests()
{
    Requests requests;
    CHECK(requests.setting("coal", true) == RequestResult::Recorded);
    CHECK(requests.add("zeta", "mod-b") == RequestResult::Recorded);
    CHECK(requests.add("alpha", "mod-b") == RequestResult::Recorded);
    CHECK(requests.setting("aluminium", true) == RequestResult::Recorded);
    CHECK(requests.add("plastics", "mod-a") == RequestResult::Recorded);
    CHECK(requests.add("coal", "mod-a") == RequestResult::Recorded);
    CHECK(requests.add("coal", "mod-a") == RequestResult::Recorded);
    CHECK(requests.setting("wood", false) == RequestResult::Recorded);
    CHECK(requests.add("bad name", "mod-a") == RequestResult::BadName);
    CHECK((Names(requests) == std::vector<std::string>{"aluminium", "plastics", "coal", "alpha", "zeta"}));
    CHECK(requests.ordered()[2].origin == "settings, mod-a");
    CHECK(!requests.contains("wood"));

    // A request of a mod wins over a 0 in the settings, in both orders.
    Requests override;
    override.setting("wood", false);
    override.add("wood", "mod");
    CHECK(override.contains("wood"));
    override.add("fabric", "mod");
    override.setting("fabric", false);
    CHECK(override.contains("fabric"));

    requests.close();
    CHECK(requests.add("iron", "mod") == RequestResult::Closed);
    CHECK(requests.setting("iron", true) == RequestResult::Closed);
    CHECK(!requests.contains("iron"));

    Requests full;
    for (std::size_t i = 0; i < kMaxResources; ++i) {
        CHECK(full.add("r" + std::to_string(i), "mod") == RequestResult::Recorded);
    }
    CHECK(full.add("more", "mod") == RequestResult::Full);
    CHECK(full.add("r0", "other") == RequestResult::Recorded);
}

void TestResolve()
{
    const std::map<std::string, ResourceInfo> game = {
        {"aluminium", Info(1, 500)}, {"coal", Info(2, 501)},      {"plastics", Info(0, 502)},
        {"oil", Info(3)},            {"steel", Info(1)},          {"mod_63908", Info(1, 503)},
        {"mod_471200", Info(1, 504)},
    };
    Requests requests;
    for (const char* name : {"steel", "oil", "nothing", "mod_63908", "mod_471200", "coal", "plastics", "aluminium"}) {
        requests.add(name, "mod");
    }
    std::vector<std::string> refused;
    EnabledSet set;
    set.resolve(
        requests.ordered(),
        [&](const char* name, ResourceInfo& info) {
            const auto found = game.find(name);
            if (found == game.end()) {
                return false;
            }
            info = found->second;
            return true;
        },
        [&](const char* name, const char* reason, const char* other) {
            refused.push_back(std::string(name) + ": " + reason + (*other ? " " : "") + other);
        });

    // mod_471200 comes before mod_63908 by name. Both names have the same slot class.
    CHECK(slotClassFor("mod_63908") == slotClassFor("mod_471200"));
    CHECK(set.all().size() == 4);
    CHECK(std::strcmp(set.all()[0].name, "aluminium") == 0);
    CHECK(std::strcmp(set.all()[1].name, "plastics") == 0);
    CHECK(std::strcmp(set.all()[2].name, "coal") == 0);
    CHECK(std::strcmp(set.all()[3].name, "mod_471200") == 0);
    CHECK((refused == std::vector<std::string>{"mod_63908: slot class collision with mod_471200",
                                               "nothing: unknown resource", "oil: no suitable truck",
                                               "steel: native construction resource"}));

    CHECK(set.byName("coal") == &set.all()[2]);
    CHECK(set.all()[2].truck == TruckType::Dumper && set.all()[2].textId == 501);
    CHECK(set.all()[0].slotClass == 1001 && set.all()[0].truck == TruckType::Open);
    CHECK(set.byName("coa") == nullptr);
    CHECK(set.byName("coal2") == nullptr);
    CHECK(set.byName("mod_63908") == nullptr);
    CHECK(set.byName(nullptr) == nullptr);
    char unterminated[kNameSize];
    std::memset(unterminated, 'a', sizeof(unterminated));
    CHECK(set.byName(unterminated) == nullptr);
    CHECK(set.bySlotClass(1001) == &set.all()[0]);
    CHECK(set.bySlotClass(1) == nullptr);
    CHECK(EnabledSet{}.byName("coal") == nullptr);
}

void TestCosts()
{
    Requests requests;
    requests.setting("wood", false);
    forEachAdditionalCost(
        "\xEF\xBB\xBF" "$COST_RESOURCE workers 31\r\n$COST_RESOURCE gravel 11\r\n"
        "\t$COST_RESOURCE wood\t5  ; logs\r\n$COST_RESOURCE wood 1\n"
        "$COST_RESOURCE oil 5\n$COST_RESOURCE missing 5\n$COST_RESOURCE Mod_1.x-y 0.125\n"
        "$COST_RESOURCE_AUTO plastics 5\n$COST_ENGINERY iron 6\n$CONSUMPTION alcohol 4\n"
        "$COST_RESOURCE food 0\n$COST_RESOURCE food -1\n$COST_RESOURCE food nan\n"
        "$COST_RESOURCE food inf\n$COST_RESOURCE food 5t\n$COST_RESOURCE food\n"
        "$COST_RESOURCE bad! 1\n$COST_RESOURCE boards 13\n# $COST_RESOURCE yellowcake 4\n"
        ";$COST_RESOURCE rawcoal 4\n// $COST_RESOURCE iron 2\nend\n$COST_RESOURCE bauxite 1\n",
        [&](std::string_view name) { requests.detect(name, "dam"); });
    CHECK((Names(requests) == std::vector<std::string>{"wood", "Mod_1.x-y", "missing", "oil"}));
    CHECK(requests.contains("wood"));
    requests.detect("wood", "other item");
    requests.add("coal", "plugin");
    requests.add("Mod_1.x-y", "plugin");
    requests.close();
    requests.detect("yellowcake", "too late");
    CHECK(!requests.contains("yellowcake"));

    EnabledSet set;
    std::vector<std::string> errors;
    set.resolve(requests.ordered(), [](std::string_view name, ResourceInfo& info) {
        info = Info(name == "coal" ? 2 : name == "oil" ? 3 : 1);
        return name != "missing";
    }, [&](const char* name, const char* reason, const char*) {
        errors.push_back(std::string(name) + " " + reason);
    });
    CHECK((errors == std::vector<std::string>{"missing unknown resource", "oil no suitable truck"}));
    CHECK(set.all().size() == 3);
    CHECK(set.byName("wood") && set.byName("wood") == &set.all().front());
    CHECK(set.byName("wood") && set.byName("wood")->slotClass == 0x44B4E968);
    CHECK(set.byName("coal") && set.byName("coal")->truck == TruckType::Dumper);
    CHECK(set.byName("Mod_1.x-y") && set.byName("Mod_1.x-y")->origin == "plugin");
}

void TestCostLimit()
{
    Requests requests;
    for (std::size_t i = 0; i < kMaxResources; ++i) {
        requests.detect("a" + std::to_string(i), "unknown");
        requests.detect("r" + std::to_string(i), "building");
    }
    CHECK(requests.add("z", "late plugin") == RequestResult::Recorded);
    EnabledSet set;
    int full = 0;
    set.resolve(requests.ordered(), [](std::string_view name, ResourceInfo& info) {
        info = Info(1);
        return !name.starts_with('a');
    }, [&](const char*, std::string_view reason, const char*) {
        if (reason == "too many resources") {
            ++full;
        }
    });
    CHECK(set.all().size() == kMaxResources);
    CHECK(set.byName("z") && full == 1);
}

} // namespace

int main()
{
    TestSlotClasses();
    TestNames();
    TestRequests();
    TestResolve();
    TestCosts();
    TestCostLimit();
    return failures == 0 ? 0 : 1;
}
