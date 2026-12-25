// Construction Resources: lets construction offices deliver more materials in Workers & Resources:
// Soviet Republic. This version installs no hooks. It only checks the game build.

#include "tesmio_api.h"

#include <windows.h>
#include <bcrypt.h>

#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstring>

#ifndef CONSTRUCTION_RESOURCES_VERSION
#error The build must define CONSTRUCTION_RESOURCES_VERSION.
#endif

namespace construction_resources {
namespace {

constexpr auto kIniPath = "plugins\\ConstructionResources.ini";
constexpr auto kIniSection = "ConstructionResources";
// Game 1.2.0.9, Steam build 26953348.
constexpr auto kExeSha256 = "3eb4649c01c6a4e01f86ace3bd8135d6359ec3774cf93e17ab69c0f1b65e6d28";

struct Pattern {
    std::size_t rva;
    const char* name;
    unsigned char bytes[16];
};

// The functions that later versions will hook.
constexpr Pattern kPatterns[] = {
    {0x107A00, "vehicle groups",
     {0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x48, 0x20, 0x44, 0x89, 0x40, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54}},
    {0x106AA0, "source test",
     {0x40, 0x53, 0x55, 0x57, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00, 0x49, 0x8B, 0xD8, 0x4C, 0x8B}},
    {0x107280, "distance score",
     {0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x40, 0x18, 0x55, 0x53, 0x56, 0x57, 0x41, 0x56, 0x48, 0x8D, 0x68}},
    {0x106120, "dispatch",
     {0x40, 0x53, 0x55, 0x41, 0x54, 0x41, 0x55, 0x41, 0x57, 0x48, 0x81, 0xEC, 0xD0, 0x00, 0x00, 0x00}},
    {0x171580, "source stock",
     {0x48, 0x8B, 0xC4, 0x53, 0x55, 0x41, 0x57, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x0F, 0x29}},
    {0x446320, "building holds resource",
     {0x40, 0x53, 0x4D, 0x8B, 0xD8, 0x48, 0x8B, 0xDA, 0x48, 0x85, 0xD2, 0x74, 0x28, 0x48, 0x8B, 0x82}},
    {0x2C6380, "ResourceGet",
     {0x40, 0x55, 0x57, 0x41, 0x56, 0x48, 0x8B, 0xEC, 0x48, 0x83, 0xEC, 0x40, 0x48, 0xC7, 0x45, 0xE0}},
};

const TsmHost* host = nullptr;
bool enabled = true;

void Log(const char* format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    host->log("construction-resources %s", text);
}

void LoadConfig()
{
    constexpr auto needed = offsetof(TsmHost, configInt) + sizeof(TsmHost::configInt);
    if (host->structSize < needed || !host->configInt) {
        Log("the host has no settings functions; using defaults");
        return;
    }
    const int raw = host->configInt(kIniPath, kIniSection, "Enabled", 1);
    if (raw != 0 && raw != 1) {
        Log("invalid Enabled=%d (range 0..1); using default 1", raw);
        return;
    }
    enabled = raw == 1;
}

bool Sha256OfExecutable(char (&hex)[65])
{
    wchar_t path[MAX_PATH]{};
    const auto length = GetModuleFileNameW(static_cast<HMODULE>(host->exeModule), path, MAX_PATH);
    if (!length || length >= MAX_PATH) {
        return false;
    }
    const HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool ok = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 &&
        BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) == 0;
    static unsigned char buffer[1 << 20];
    while (ok) {
        DWORD read = 0;
        if (!ReadFile(file, buffer, sizeof(buffer), &read, nullptr)) {
            ok = false;
            break;
        }
        if (read == 0) {
            break;
        }
        ok = BCryptHashData(hash, buffer, read, 0) == 0;
    }
    unsigned char digest[32]{};
    ok = ok && BCryptFinishHash(hash, digest, sizeof(digest), 0) == 0;
    if (hash) {
        BCryptDestroyHash(hash);
    }
    if (algorithm) {
        BCryptCloseAlgorithmProvider(algorithm, 0);
    }
    CloseHandle(file);
    if (!ok) {
        return false;
    }
    for (int i = 0; i < 32; ++i) {
        std::snprintf(hex + i * 2, 3, "%02x", digest[i]);
    }
    return true;
}

bool BytesMatch(const Pattern& pattern)
{
    constexpr auto size = sizeof(pattern.bytes);
    const unsigned char* address = host->exeBase + pattern.rva;
    return pattern.rva <= host->exeSize && size <= host->exeSize - pattern.rva &&
        host->readablePtr(address, size) && std::memcmp(address, pattern.bytes, size) == 0;
}

// The exe hash identifies the build. A byte difference in a known build can come from the hook of
// another mod, so it only goes to the log.
bool VerifyBuild()
{
    char hash[65]{};
    if (!Sha256OfExecutable(hash)) {
        Log("could not compute the SOVIET64.exe SHA-256");
        return false;
    }
    if (std::strcmp(hash, kExeSha256) != 0) {
        Log("SOVIET64.exe SHA-256 %s differs from the tested build", hash);
        return false;
    }
    for (const auto& pattern : kPatterns) {
        if (!BytesMatch(pattern)) {
            Log("bytes differ at RVA 0x%zX (%s); another mod can have a hook there", pattern.rva, pattern.name);
        }
    }
    return true;
}

} // namespace
} // namespace construction_resources

extern "C" __declspec(dllexport) const char TsmPluginTargetVersion[] = "0.4.6";

extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion()
{
    return TSM_API_VERSION;
}

extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* tsm, TsmPluginInfo* info)
{
    using namespace construction_resources;
    constexpr auto needed = offsetof(TsmHost, readablePtr) + sizeof(TsmHost::readablePtr);
    if (!tsm || !info || tsm->apiVersion != TSM_API_VERSION || tsm->structSize < needed || !tsm->log ||
        !tsm->readablePtr || !tsm->exeModule || !tsm->exeBase) {
        return 1;
    }
    info->name = "Construction Resources";
    info->version = CONSTRUCTION_RESOURCES_VERSION;
    host = tsm;
    LoadConfig();
    Log("%s settings: Enabled=%d", CONSTRUCTION_RESOURCES_VERSION, enabled);
    return 0;
}

extern "C" __declspec(dllexport) int TsmPluginStart()
{
    using namespace construction_resources;
    if (!host) {
        return 1;
    }
    if (!enabled) {
        Log("disabled in ConstructionResources.ini (Enabled=0)");
        return 1;
    }
    if (!VerifyBuild()) {
        Log("feature disabled");
        return 1;
    }
    Log("build check done; this version has no hooks, so game behaviour is unchanged");
    return 0;
}
