// Construction Resources: lets construction offices deliver more materials in Workers & Resources:
// Soviet Republic. Phase 1: aluminium with the open trucks of an office, from the sources that the player
// already assigned. There is no save data.

#include "office_logic.h"
#include "tesmio_api.h"

#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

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

// The game functions that the plugin calls. installInlineHook checks the hook sites itself.
constexpr std::size_t kAppendPointer = 0x54960;
constexpr std::size_t kFree = 0x1A90;
constexpr std::size_t kSourceStock = 0x16A490;
constexpr std::size_t kHolds = 0x446320;
constexpr std::size_t kResourceGet = 0x2C6380;

constexpr Pattern kPatterns[] = {
    {kAppendPointer, "append pointer",
     {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x41, 0x08, 0x48, 0x8B}},
    {kFree, "free",
     {0x48, 0x83, 0xEC, 0x28, 0x4C, 0x8B, 0xCA, 0x48, 0x83, 0xC8, 0xFF, 0x33, 0xD2, 0x49, 0xF7, 0xF0}},
    {kSourceStock, "source stock",
     {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x60, 0x49, 0x8B, 0xC0, 0x48, 0x8B, 0xDA}},
    {kHolds, "building holds resource",
     {0x40, 0x53, 0x4D, 0x8B, 0xD8, 0x48, 0x8B, 0xDA, 0x48, 0x85, 0xD2, 0x74, 0x28, 0x48, 0x8B, 0x82}},
    {kResourceGet, "ResourceGet",
     {0x40, 0x55, 0x57, 0x41, 0x56, 0x48, 0x8B, 0xEC, 0x48, 0x83, 0xEC, 0x40, 0x48, 0xC7, 0x45, 0xE0}},
};

// Building type of a customs house. The game does not test its stock.
constexpr std::size_t kBuildingDefinition = 0x318;
constexpr std::size_t kBuildingType = 0x368;
constexpr int kCustomsHouse = 0x14;
// Building type of a cargo station. 446320 is always false for it.
constexpr int kCargoStation = 0;
constexpr float kMinimumStock = 0.5f;
// The native order code for steel. An open truck loads with it.
constexpr int kSteelOrder = 3;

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

// ---- game functions ----

template <class Function>
Function* GameFunction(std::size_t rva)
{
    return reinterpret_cast<Function*>(host->exeBase + rva);
}

void* ResourceGet(void* world, const char* name)
{
    return GameFunction<void*(void*, const char*)>(kResourceGet)(world, name);
}

bool Holds(void* world, void* building, void* resource)
{
    if (GameFunction<bool(void*, void*, void*)>(kHolds)(world, building, resource)) {
        return true;
    }
    const void* definition = building ? readAt<const void*>(building, kBuildingDefinition) : nullptr;
    return definition && readAt<int>(definition, kBuildingType) == kCargoStation && listsResource(building, resource);
}

bool HasStock(void* world, void* resource, void* source)
{
    const void* definition = readAt<const void*>(source, kBuildingDefinition);
    if (definition && readAt<int>(definition, kBuildingType) == kCustomsHouse) {
        return true;
    }
    return GameFunction<bool(void*, void*, void*, float)>(kSourceStock)(world, resource, source, kMinimumStock);
}

// ---- hooks ----

// True only after all hooks are installed. Before that, each detour only calls the original.
bool active = false;

// The vehicle for which the game selects a job on this thread.
thread_local const void* selectingVehicle = nullptr;

class SelectingVehicle {
public:
    explicit SelectingVehicle(const void* vehicle) : previous_(selectingVehicle) { selectingVehicle = vehicle; }
    ~SelectingVehicle() { selectingVehicle = previous_; }
    SelectingVehicle(const SelectingVehicle&) = delete;
    SelectingVehicle& operator=(const SelectingVehicle&) = delete;

private:
    const void* previous_;
};

// The game makes the material list again on each load, so the plugin adds the resource when it needs it.
void EnsureListed(void* world)
{
    static const void* refusedList = nullptr;
    static bool refusalLogged = false;
    if (!world) {
        return;
    }
    auto* materials = reinterpret_cast<PointerVector*>(static_cast<unsigned char*>(world) + kWorldMaterials);
    if (!isMaterialList(*materials) || isListed(*materials) || materials->begin == refusedList) {
        return;
    }
    void* resource = ResourceGet(world, kResource);
    if (!isAdditionalResource(resource)) {
        refusedList = materials->begin;
        if (!refusalLogged) {
            refusalLogged = true;
            Log("%s is missing or is not an open truck resource; not added", kResource);
        }
        return;
    }
    GameFunction<void(PointerVector*, void**)>(kAppendPointer)(materials, &resource);
    Log("added %s to the construction materials", kResource);
}

using SelectJobFunction = void*(void*, void*, void*, void*);
using SelectTargetJobFunction = void*(void*, void*, void*, void*, void*, int, void*);
using FindSourceFunction = void*(void*, void*, void*, bool);
using SiteSuppliedFunction = bool(void*, void*, PointerVector*);
using DispatchFunction = bool(void*, void*, void*);
using CarriedMaterialsFunction = PointerVector*(void*, PointerVector*, PointerVector*);
using SelectVehicleFunction = void*(void*, float, void*, PointerVector*);

SelectJobFunction* originalSelectJob = nullptr;
SelectTargetJobFunction* originalSelectTargetJob = nullptr;
FindSourceFunction* originalFindSource = nullptr;
SiteSuppliedFunction* originalSiteSupplied = nullptr;
DispatchFunction* originalDispatch = nullptr;
CarriedMaterialsFunction* originalCarriedMaterials = nullptr;
SelectVehicleFunction* originalSelectVehicle = nullptr;

// 168170 is only for a vehicle that is away from the office parking (order code 14). Parked trucks use
// CarriedMaterialsDetour and SelectVehicleDetour.
void* SelectJobDetour(void* world, void* job, void* vehicle, void* office)
{
    if (!active) {
        return originalSelectJob(world, job, vehicle, office);
    }
    EnsureListed(world);
    const SelectingVehicle selecting(vehicle);
    return originalSelectJob(world, job, vehicle, office);
}

void* SelectTargetJobDetour(void* world, void* job, void* vehicle, void* office, void* target, int argument6,
                            void* argument7)
{
    if (!active) {
        return originalSelectTargetJob(world, job, vehicle, office, target, argument6, argument7);
    }
    EnsureListed(world);
    const SelectingVehicle selecting(vehicle);
    return originalSelectTargetJob(world, job, vehicle, office, target, argument6, argument7);
}

void* FindSourceDetour(void* world, void* resource, void* office, bool testStock)
{
    if (!active || !office || !isAdditionalResource(resource)) {
        return originalFindSource(world, resource, office, testStock);
    }
    if (selectingVehicle && !isOpenTruck(selectingVehicle)) {
        return nullptr;
    }
    return findSource(
        office, resource, testStock,
        [world](void* source, void* held) { return Holds(world, source, held); },
        [world](void* source, void* held) { return HasStock(world, held, source); });
}

// The original returns true when the offices can supply all materials. It owns the storage of `needs`.
bool SiteSuppliedDetour(void* world, void* site, PointerVector* needs)
{
    if (!active || !needs || !site || needs->begin == needs->end) {
        return originalSiteSupplied(world, site, needs);
    }
    EnsureListed(world);
    const auto removed = eraseSuppliable(needs, [world, site](void* resource) {
        return canSupply(site, resource,
                         [world](void* source, void* held) { return Holds(world, source, held); });
    });
    if (removed == 0 || needs->begin != needs->end) {
        return originalSiteSupplied(world, site, needs);
    }
    // The original returns false for an empty list, so do its work here.
    GameFunction<void(void*, std::size_t, std::size_t)>(kFree)(
        needs->begin, static_cast<std::size_t>(needs->capacity - needs->begin), sizeof(void*));
    *needs = {};
    return true;
}

bool DispatchDetour(void* world, void* job, void* office)
{
    if (!active || !job) {
        return originalDispatch(world, job, office);
    }
    void* vehicle = readAt<void*>(job, kJobVehicle);
    const void* resource = readAt<const void*>(job, kJobResource);
    const bool sent = originalDispatch(world, job, office);
    // The game writes order code 0 for a resource that it does not know.
    if (sent && isAdditionalResource(resource) && isOpenTruck(vehicle) && readAt<int>(vehicle, kVehicleOrder) == 0) {
        writeAt(vehicle, kVehicleOrder, kSteelOrder);
    }
    return sent;
}

// Makes the list of materials that the idle vehicles can carry. The game uses fixed positions of the
// material list, so add the resource for an open truck. The original makes `out`.
PointerVector* CarriedMaterialsDetour(void* world, PointerVector* out, PointerVector* vehicles)
{
    if (!active) {
        return originalCarriedMaterials(world, out, vehicles);
    }
    EnsureListed(world);
    PointerVector* const carried = originalCarriedMaterials(world, out, vehicles);
    if (!world || !carried || !vehicles ||
        std::none_of(vehicles->begin, vehicles->end, [](const void* vehicle) { return isOpenTruck(vehicle); })) {
        return carried;
    }
    void* resource = listedResource(readAt<PointerVector>(world, kWorldMaterials));
    if (resource && !contains(*carried, resource)) {
        GameFunction<void(PointerVector*, void**)>(kAppendPointer)(carried, &resource);
    }
    return carried;
}

// Selects the vehicle for a job. For an additional resource, give the original only the open trucks. It
// only reads the list.
void* SelectVehicleDetour(void* world, float amount, void* resource, PointerVector* vehicles)
{
    if (!active || !vehicles || !isAdditionalResource(resource)) {
        return originalSelectVehicle(world, amount, resource, vehicles);
    }
    std::vector<void*> trucks = openTrucks(*vehicles);
    PointerVector list{trucks.data(), trucks.data() + trucks.size(), trucks.data() + trucks.size()};
    return originalSelectVehicle(world, amount, resource, &list);
}

struct Hook {
    std::size_t rva;
    const char* name;
    void* detour;
    void** original;
    unsigned char expect[20];
    std::size_t stolen;
};

// Returns the number of installed hooks.
int InstallHooks()
{
    const Hook hooks[] = {
        {0x168170, "select job", reinterpret_cast<void*>(&SelectJobDetour),
         reinterpret_cast<void**>(&originalSelectJob),
         {0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x40, 0x18, 0x48, 0x89, 0x50, 0x10, 0x55, 0x56, 0x57}, 14},
        {0x168900, "select job for a target", reinterpret_cast<void*>(&SelectTargetJobDetour),
         reinterpret_cast<void**>(&originalSelectTargetJob),
         {0x48, 0x8B, 0xC4, 0x55, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0x68, 0xB9}, 16},
        {0x16E290, "find source", reinterpret_cast<void*>(&FindSourceDetour),
         reinterpret_cast<void**>(&originalFindSource),
         {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18}, 15},
        {0x16ABD0, "site supplied", reinterpret_cast<void*>(&SiteSuppliedDetour),
         reinterpret_cast<void**>(&originalSiteSupplied),
         {0x4C, 0x89, 0x44, 0x24, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56}, 14},
        {0x169440, "dispatch", reinterpret_cast<void*>(&DispatchDetour),
         reinterpret_cast<void**>(&originalDispatch),
         {0x48, 0x8B, 0xC4, 0x41, 0x56, 0x48, 0x81, 0xEC, 0x80, 0x00,
          0x00, 0x00, 0x48, 0xC7, 0x40, 0xA8, 0xFE, 0xFF, 0xFF, 0xFF}, 20},
        {0x16D550, "carried materials", reinterpret_cast<void*>(&CarriedMaterialsDetour),
         reinterpret_cast<void**>(&originalCarriedMaterials),
         {0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x48, 0x20, 0x4C, 0x89, 0x40, 0x18, 0x48, 0x89, 0x50, 0x10}, 15},
        {0x16E490, "select vehicle", reinterpret_cast<void*>(&SelectVehicleDetour),
         reinterpret_cast<void**>(&originalSelectVehicle),
         {0x40, 0x55, 0x41, 0x55, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x45, 0x33, 0xF6, 0x49, 0x8B, 0xE8}, 16},
    };
    int installed = 0;
    for (const Hook& hook : hooks) {
        if (!host->installInlineHook(host->exeBase + hook.rva, hook.detour, hook.original, hook.expect, hook.stolen,
                                     hook.name)) {
            Log("could not install the hook at RVA 0x%zX (%s); feature disabled", hook.rva, hook.name);
            return installed;
        }
        ++installed;
    }
    active = true;
    return installed;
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
    static_assert(offsetof(TsmHost, installInlineHook) < offsetof(TsmHost, readablePtr));
    if (!tsm || !info || tsm->apiVersion != TSM_API_VERSION || tsm->structSize < needed || !tsm->log ||
        !tsm->installInlineHook || !tsm->readablePtr || !tsm->exeModule || !tsm->exeBase) {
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
    // A plugin with an installed hook must stay loaded, so only a failure of the first hook returns 1.
    const int installed = InstallHooks();
    if (installed == 0) {
        return 1;
    }
    if (active) {
        Log("%d hooks installed; offices can deliver %s with open trucks", installed, kResource);
    }
    return 0;
}
