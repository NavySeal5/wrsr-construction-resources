// Use the built DLL with a test host. The test executable must fail the game build check.
#include "../include/construction_resources_api.h"
#include "tesmio_api.h"

#include <windows.h>

#include <cstdio>
#include <cstring>

extern "C" __declspec(dllimport) int TsmPluginInit(const TsmHost*, TsmPluginInfo*);
extern "C" __declspec(dllimport) int TsmPluginStart();

namespace {

const ConstructionResourcesApi* service = nullptr;
int hookCalls = 0;

int Provide(const char* name, unsigned version, const void* api)
{
    if (std::strcmp(name, CONSTRUCTION_RESOURCES_SERVICE) || version != CONSTRUCTION_RESOURCES_API_VERSION) {
        return 0;
    }
    service = static_cast<const ConstructionResourcesApi*>(api);
    return 1;
}

void Log(const char*, ...) {}

} // namespace

int main()
{
    TsmHost host{};
    host.apiVersion = TSM_API_VERSION;
    host.structSize = sizeof(host);
    host.exeModule = GetModuleHandleW(nullptr);
    host.exeBase = static_cast<unsigned char*>(host.exeModule);
    host.log = Log;
    host.provide = Provide;
    host.readablePtr = [](const void*, size_t) { return 0; };
    host.installInlineHook = [](void*, void*, void**, const unsigned char*, size_t, const char*) {
        ++hookCalls;
        return 0;
    };
    TsmPluginInfo info{};
    if (TsmPluginInit(&host, &info) || !service || !service->enable("wood", "test") || !service->isEnabled("wood")) {
        std::puts("The service did not record the request before startup.");
        return 1;
    }

    // The DLL must stay loaded because the test host has a pointer to its service.
    if (TsmPluginStart() != 0 || hookCalls != 0) {
        std::puts("A failed build check must keep the service loaded without hooks.");
        return 1;
    }
    if (service->isEnabled("wood") || service->enable("coal", "test")) {
        std::puts("The disabled service must report no resources and refuse new requests.");
        return 1;
    }
    return 0;
}
