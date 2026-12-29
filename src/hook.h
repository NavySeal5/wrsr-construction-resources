// Install a game hook through TesmioLoader. Vanilla UI Extender is optional.
#pragma once

#include "tesmio_api.h"
#include "vanilla_ui_extender_api.h"

#include <cstddef>
#include <cwchar>

namespace construction_resources {

struct Hook {
    std::size_t rva;
    const char* name;
    void* detour;
    void** original;
    unsigned char expect[20];
    std::size_t stolen;
};

inline void reportHookFailure(const TsmHost& host, const char* name, const void* site)
{
    constexpr auto consumeEnd = offsetof(TsmHost, consume) + sizeof(TsmHost::consume);
    if (host.structSize < consumeEnd || !host.consume) {
        return;
    }
    using Ui = TsmVanillaUIExtenderApi;
    const auto* ui = static_cast<const Ui*>(
        host.consume(TSM_SERVICE_VANILLA_UI_EXTENDER, TSM_VANILLA_UI_EXTENDER_VERSION));
    constexpr auto reportEnd = offsetof(Ui, reportProblem) + sizeof(Ui::reportProblem);
    if (!ui || ui->structSize < reportEnd || !ui->reportProblem) {
        return;
    }

    wchar_t reason[256];
    swprintf_s(reason, L"The mod is off. TesmioLoader could not install the \"%hs\" hook.", name);
    const TsmProblem problem{sizeof(problem), L"Construction Resources", reason, site, nullptr};
    ui->reportProblem(&problem);
}

inline bool installHook(const TsmHost& host, const Hook& hook)
{
    auto* const site = host.exeBase + hook.rva;
    if (host.installInlineHook(site, hook.detour, hook.original, hook.expect, hook.stolen, hook.name)) {
        return true;
    }
    reportHookFailure(host, hook.name, site);
    return false;
}

} // namespace construction_resources
