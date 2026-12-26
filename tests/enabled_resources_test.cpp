// Tests for src/enabled_resources.h and src/request_file.h.
#include "../src/request_file.h"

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

void TestParser()
{
    const auto plain = parseRequestFile("\xEF\xBB\xBF" "aluminium\r\n\r\n  wood \t\r\n; comment\r\n # other\r\nplastics");
    CHECK((plain.names == std::vector<std::string>{"aluminium", "wood", "plastics"}));
    CHECK(plain.invalid.empty() && !plain.tooMany);
    CHECK(parseRequestFile("").names.empty());
    CHECK(parseRequestFile("\xEF\xBB\xBF").names.empty());

    const auto bad = parseRequestFile("two words\nwood # no\n" + std::string(100, 'a') + "\ncoal\n");
    CHECK((bad.names == std::vector<std::string>{"coal"}));
    CHECK(bad.invalid.size() == 3 && bad.invalid[2].size() == kNameSize);
    CHECK(parseRequestFile(std::string("wo\0od\n", 6)).names.empty());

    std::string many;
    for (std::size_t i = 0; i <= kMaxResources; ++i) {
        many += "r" + std::to_string(i) + "\n";
    }
    CHECK(parseRequestFile(many).names.size() == kMaxResources);
    CHECK(parseRequestFile(many).tooMany);
    std::string garbage;
    for (int i = 0; i < 100; ++i) {
        garbage += "?\n";
    }
    CHECK(parseRequestFile(garbage).invalid.size() == kMaxInvalidReports);
}

} // namespace

int main()
{
    TestSlotClasses();
    TestNames();
    TestRequests();
    TestResolve();
    TestParser();
    return failures == 0 ? 0 : 1;
}
