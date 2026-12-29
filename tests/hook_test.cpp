// Use a test host and a test extender. No game code runs.
#include "../src/hook.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

#define CHECK(condition)                                                      \
    do {                                                                      \
        if (!(condition)) {                                                   \
            std::printf("line %d: check failed: %s\n", __LINE__, #condition); \
            std::exit(1);                                                     \
        }                                                                     \
    } while (false)

unsigned char image[64]{};
const construction_resources::Hook hook{16, "find source", nullptr, nullptr, {}, 15};
TsmVanillaUIExtenderApi ui{};
int lookups = 0;
int reports = 0;
int accepted = 1;

const void* Consume(const char* name, unsigned version)
{
    ++lookups;
    CHECK(std::strcmp(name, TSM_SERVICE_VANILLA_UI_EXTENDER) == 0);
    CHECK(version == TSM_VANILLA_UI_EXTENDER_VERSION);
    return &ui;
}

int Report(const TsmProblem* problem)
{
    ++reports;
    CHECK(problem && problem->structSize == sizeof(*problem));
    CHECK(std::wcscmp(problem->mod, L"Construction Resources") == 0);
    CHECK(std::wcsstr(problem->reason, L"find source") && std::wcslen(problem->reason) <= 255);
    CHECK(problem->site == image + hook.rva && !problem->target);
    return accepted;
}

} // namespace

int main()
{
    TsmHost host{};
    host.structSize = sizeof(host);
    host.exeBase = image;
    host.consume = Consume;
    host.installInlineHook = [](void*, void*, void**, const unsigned char*, size_t, const char*) { return 1; };
    CHECK(installHook(host, hook));
    CHECK(lookups == 0);

    host.installInlineHook = [](void* site, void*, void**, const unsigned char* bytes, size_t count, const char* name) {
        CHECK(site == image + hook.rva && name == hook.name);
        CHECK(bytes == hook.expect && count == hook.stolen);
        return 0;
    };
    ui.reportProblem = Report;
    ui.structSize = offsetof(TsmVanillaUIExtenderApi, reportProblem) + sizeof(ui.reportProblem);
    CHECK(!installHook(host, hook));
    CHECK(lookups == 1 && reports == 1);
    accepted = 0; // The extender cannot show the dialog.
    CHECK(!installHook(host, hook));
    CHECK(lookups == 2 && reports == 2);

    // The host or the extender can supply a shorter table or omit a function.
    --ui.structSize;
    CHECK(!installHook(host, hook));
    ui.structSize = sizeof(ui);
    ui.reportProblem = nullptr;
    CHECK(!installHook(host, hook));
    CHECK(lookups == 4 && reports == 2);
    host.structSize = offsetof(TsmHost, consume);
    CHECK(!installHook(host, hook));
    CHECK(lookups == 4);
    host.structSize = sizeof(host);
    host.consume = nullptr;
    CHECK(!installHook(host, hook));
    host.consume = [](const char*, unsigned) -> const void* { return nullptr; };
    CHECK(!installHook(host, hook));
    CHECK(reports == 2);
    return 0;
}
