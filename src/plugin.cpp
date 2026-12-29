// Construction Resources: lets construction offices deliver more materials in Workers & Resources:
// Soviet Republic. The settings and other mods request resources by their internal names. Each resource
// goes with one truck type of an office and has its own source row. The game saves this row with its slot
// class. The plugin has no save data of its own.

#include "construction_resources_api.h"
#include "office_logic.h"
#include "request_file.h"
#include "source_row.h"
#include "tesmio_api.h"
#include "workshop_files.h"

#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#ifndef CONSTRUCTION_RESOURCES_VERSION
#error The build must define CONSTRUCTION_RESOURCES_VERSION.
#endif

namespace construction_resources {
namespace {

constexpr auto kIniPath = "plugins\\ConstructionResources.ini";
constexpr auto kIniSection = "ConstructionResources";
constexpr auto kRequestFileName = L"construction_resources.txt";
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
constexpr std::size_t kAppendSlot = 0x21BF00;
constexpr std::size_t kConnected = 0x446DF0;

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
    {kAppendSlot, "append source slot",
     {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x41, 0x08, 0x48, 0x8B}},
    {kConnected, "connected buildings",
     {0x44, 0x88, 0x4C, 0x24, 0x20, 0x44, 0x89, 0x44, 0x24, 0x18, 0x55, 0x56, 0x41, 0x55, 0x41, 0x56}},
};

// Building type of a customs house. The game does not test its stock.
constexpr int kCustomsHouse = 0x14;
// Building type of a cargo station. 446320 is always false for it.
constexpr int kCargoStation = 0;
// The world object. It exists before a republic is loaded.
constexpr std::size_t kWorld = 0xA1EF20;
constexpr float kMinimumStock = 0.5f;
// The native order code for steel. An open truck loads with it.
constexpr int kSteelOrder = 3;

const TsmHost* host = nullptr;
bool enabled = true;
// True after the service is published. Then the DLL must stay loaded.
bool provided = false;

std::mutex requestMutex; // Other plugins can call the service while requests are open.
Requests requests;
EnabledSet enabledSet; // Written one time, at the first building definition.

void Log(const char* format, ...)
{
    char text[2304]; // The line with the enabled names is long.
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    host->log("construction-resources %s", text);
}

RequestResult Request(std::string_view name, const char* origin)
{
    const std::scoped_lock lock(requestMutex);
    const RequestResult result = requests.add(name, origin);
    const char* reason = result == RequestResult::BadName ? "bad name"
        : result == RequestResult::Closed                 ? "too late"
        : result == RequestResult::Full                   ? "too many resources"
                                                          : nullptr;
    if (reason) {
        Log("request for \"%.*s\" from %s refused: %s", static_cast<int>(std::min<std::size_t>(name.size(), 40)),
            name.data(), origin, reason);
    }
    return result;
}

bool ConfigFlag(const char* key, int fallback)
{
    const int raw = host->configInt(kIniPath, kIniSection, key, fallback);
    if (raw != 0 && raw != 1) {
        Log("invalid %s=%d (range 0..1); using default %d", key, raw, fallback);
        return fallback == 1;
    }
    return raw == 1;
}

void LoadExtraResources()
{
    constexpr auto needed = offsetof(TsmHost, configString) + sizeof(TsmHost::configString);
    if (host->structSize < needed || !host->configString) {
        Log("the host has no text settings function; ExtraResources is ignored");
        return;
    }
    char text[2048]{};
    host->configString(kIniPath, kIniSection, "ExtraResources", text, static_cast<int>(sizeof(text)), "");
    std::string_view rest(text);
    while (!rest.empty()) {
        const std::size_t comma = rest.find(',');
        std::string_view name = rest.substr(0, comma);
        rest.remove_prefix(comma == std::string_view::npos ? rest.size() : comma + 1);
        const std::size_t first = name.find_first_not_of(" \t");
        if (first == std::string_view::npos) {
            continue;
        }
        name = name.substr(first, name.find_last_not_of(" \t") - first + 1);
        Request(name, "settings");
    }
}

void LoadConfig()
{
    constexpr auto needed = offsetof(TsmHost, configInt) + sizeof(TsmHost::configInt);
    if (host->structSize < needed || !host->configInt) {
        Log("the host has no settings functions; using defaults");
        return;
    }
    enabled = ConfigFlag("Enabled", 1);
    if (!enabled) {
        return;
    }
    for (const char* name : kKnownResources) {
        const bool on = ConfigFlag(name, 0);
        const std::scoped_lock lock(requestMutex);
        requests.setting(name, on);
    }
    LoadExtraResources();
}

// ---- service for other plugins ----

int EnableResource(const char* resource, const char* mod) noexcept
{
    try {
        if (!resource) {
            return 0;
        }
        const std::string_view name(resource, strnlen(resource, 64));
        const std::string origin = mod && *mod ? std::string(mod, strnlen(mod, 64)) : std::string("unnamed mod");
        return Request(name, origin.c_str()) == RequestResult::Recorded ? 1 : 0;
    } catch (...) {
        return 0;
    }
}

int IsResourceEnabled(const char* resource) noexcept
{
    try {
        if (!resource) {
            return 0;
        }
        const std::scoped_lock lock(requestMutex);
        // If startup failed, requests are closed and the enabled set is empty.
        if (requests.closed()) {
            return enabledSet.byName(resource) ? 1 : 0;
        }
        return requests.contains(std::string_view(resource, strnlen(resource, 64))) ? 1 : 0;
    } catch (...) {
        return 0;
    }
}

constexpr ConstructionResourcesApi kService{sizeof(ConstructionResourcesApi), &EnableResource, &IsResourceEnabled};

// ---- requests of mods without a DLL ----

std::string Printable(const std::wstring& text)
{
    std::string result;
    for (const wchar_t c : text) {
        result += c >= 0x20 && c < 0x7F ? static_cast<char>(c) : '?';
    }
    return result;
}

void LoadRequestFiles()
{
    wchar_t path[MAX_PATH]{};
    const auto length = GetModuleFileNameW(static_cast<HMODULE>(host->exeModule), path, MAX_PATH);
    if (!length || length >= MAX_PATH) {
        Log("could not find the game folder; construction_resources.txt files are not read");
        return;
    }
    std::wstring game(path, length);
    game.erase(game.find_last_of(L'\\'));
    for (const std::wstring& folder : itemFolders(game)) {
        const std::string item = Printable(folder.substr(folder.find_last_of(L'\\') + 1));
        std::string contents;
        const FileState state = readSmallFile(folder + L'\\' + kRequestFileName, kMaxRequestFileSize, contents);
        if (state == FileState::Missing) {
            continue;
        }
        if (state != FileState::Read) {
            Log("item %s: construction_resources.txt %s; ignored", item.c_str(),
                state == FileState::TooLarge ? "is larger than 64 KB" : "cannot be read");
            continue;
        }
        const RequestFile file = parseRequestFile(contents);
        for (const std::string& line : file.invalid) {
            Log("item %s: invalid resource name \"%s\"", item.c_str(), line.c_str());
        }
        if (file.tooMany) {
            Log("item %s: too many names; the rest is ignored", item.c_str());
        }
        for (const std::string& name : file.names) {
            Request(name, item.c_str());
        }
    }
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
    if (pattern.rva > host->exeSize || size > host->exeSize - pattern.rva) {
        return false;
    }
    const unsigned char* address = host->exeBase + pattern.rva;
    return host->readablePtr(address, size) && std::memcmp(address, pattern.bytes, size) == 0;
}

// The file hash identifies the build. Check the functions in memory before we call them directly.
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
            Log("cannot verify the game function at RVA 0x%zX (%s)", pattern.rva, pattern.name);
            return false;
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
    return definition && readAt<int>(definition, kDefinitionBuildingType) == kCargoStation &&
        listsResource(building, resource);
}

bool HasStock(void* world, void* resource, void* source)
{
    const void* definition = readAt<const void*>(source, kBuildingDefinition);
    if (definition && readAt<int>(definition, kDefinitionBuildingType) == kCustomsHouse) {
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

int BuildingText(TruckType truck)
{
    switch (truck) {
    case TruckType::Covered: return 0x61D;
    case TruckType::Open: return 0x619;
    case TruckType::Dumper: return 0x61A;
    case TruckType::Concrete: return 0x61B;
    default: return 0x5F4;
    }
}

// Call this when the game stores its first building definition. The resources of the game and of the
// resources plugin exist then.
void ResolveEnabled()
{
    const std::scoped_lock lock(requestMutex);
    if (requests.closed()) {
        return;
    }
    requests.close();
    enabledSet.resolve(
        requests.ordered(),
        [](const char* name, ResourceInfo& info) {
            const void* resource = ResourceGet(host->exeBase + kWorld, name);
            if (!resource) {
                return false;
            }
            info = readResourceInfo(resource);
            return true;
        },
        [](const char* name, const char* reason, const char* other) {
            Log("resource %s refused: %s%s%s", name, reason, *other ? " " : "", other);
        });
    std::string names;
    for (const EnabledResource& entry : enabledSet.all()) {
        if (sourceRowTextCount < static_cast<int>(std::size(sourceRowTexts))) {
            sourceRowTexts[sourceRowTextCount] = {entry.slotClass, entry.textId, BuildingText(entry.truck), 0};
            ++sourceRowTextCount;
        }
        names += names.empty() ? "" : ", ";
        names += entry.name;
    }
    if (names.empty()) {
        Log("no resource is enabled");
    } else {
        Log("enabled resources: %s", names.c_str());
    }
}

// The game makes the material list again on each load, so the plugin adds the resources when it needs them.
void EnsureListed(void* world)
{
    // The list that the plugin handled last. It stops the calls for a resource that cannot be added.
    static const void* handledBegin = nullptr;
    static const void* handledEnd = nullptr;
    static bool logged[kMaxResources] = {};
    if (!world || enabledSet.all().empty()) {
        return;
    }
    auto* materials = reinterpret_cast<PointerVector*>(static_cast<unsigned char*>(world) + kWorldMaterials);
    if (!isMaterialList(*materials) || (materials->begin == handledBegin && materials->end == handledEnd)) {
        return;
    }
    for (const EnabledResource* entry : missingMaterials(*materials, enabledSet)) {
        void* resource = ResourceGet(world, entry->name);
        const auto index = static_cast<std::size_t>(entry - enabledSet.all().data());
        const bool usable = enabledResource(resource, enabledSet) == entry;
        if (usable) {
            GameFunction<void(PointerVector*, void**)>(kAppendPointer)(materials, &resource);
        }
        if (!logged[index]) {
            logged[index] = true;
            if (usable) {
                Log("added %s to the construction materials", entry->name);
            } else {
                Log("%s is missing; not added to the construction materials", entry->name);
            }
        }
    }
    handledBegin = materials->begin;
    handledEnd = materials->end;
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

using StoreDefinitionFunction = void(void*, void*);
StoreDefinitionFunction* originalStoreDefinition = nullptr;

// The game draws, saves, loads, copies and clears one row for each slot of the definition. So one more
// slot in the definition is enough for a new row.
void StoreDefinitionDetour(void* definitions, void* definition)
{
    static bool logged = false;
    if (active) {
        ResolveEnabled();
    }
    if (active && definition) {
        auto* slots = reinterpret_cast<GameVector<SourceSlot>*>(static_cast<unsigned char*>(definition) +
                                                                kDefinitionSlots);
        for (const int slotClass : missingSourceRows(definition, enabledSet)) {
            const SourceSlot slot{nullptr, slotClass, 0};
            GameFunction<void(GameVector<SourceSlot>*, const SourceSlot*)>(kAppendSlot)(slots, &slot);
            if (!logged) {
                logged = true;
                Log("added the source rows to the construction offices");
            }
        }
    }
    originalStoreDefinition(definitions, definition);
}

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
    const EnabledResource* entry = active && office ? enabledResource(resource, enabledSet) : nullptr;
    if (!entry) {
        return originalFindSource(world, resource, office, testStock);
    }
    if (selectingVehicle && !isRoadTruck(selectingVehicle, entry->truck)) {
        return nullptr;
    }
    return findSource(
        office, resource, entry->slotClass, testStock,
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
    const auto removed = eraseSuppliable(needs, enabledSet, [world, site](void* resource, const EnabledResource& entry) {
        return canSupply(site, resource, entry,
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
    const EnabledResource* entry = sent ? enabledResource(resource, enabledSet) : nullptr;
    if (entry && isRoadTruck(vehicle, entry->truck) && readAt<int>(vehicle, kVehicleOrder) == 0) {
        writeAt(vehicle, kVehicleOrder, kSteelOrder);
    }
    return sent;
}

// Makes the list of materials that the idle vehicles can carry. The game uses fixed positions of the
// material list, so add the resources for the truck types that are present. The original makes `out`.
PointerVector* CarriedMaterialsDetour(void* world, PointerVector* out, PointerVector* vehicles)
{
    if (!active) {
        return originalCarriedMaterials(world, out, vehicles);
    }
    EnsureListed(world);
    PointerVector* const carried = originalCarriedMaterials(world, out, vehicles);
    if (!world || !carried || !vehicles) {
        return carried;
    }
    const auto materials = readAt<PointerVector>(world, kWorldMaterials);
    if (!isMaterialList(materials)) {
        return carried;
    }
    for (void* resource : carriedAdditions(materials, *vehicles, *carried, enabledSet)) {
        GameFunction<void(PointerVector*, void**)>(kAppendPointer)(carried, &resource);
    }
    return carried;
}

// Selects the vehicle for a job. For an additional resource, give the original only the trucks of its
// type. It only reads the list.
void* SelectVehicleDetour(void* world, float amount, void* resource, PointerVector* vehicles)
{
    const EnabledResource* entry = active && vehicles ? enabledResource(resource, enabledSet) : nullptr;
    if (!entry) {
        return originalSelectVehicle(world, amount, resource, vehicles);
    }
    std::vector<void*> trucks = trucksOfType(*vehicles, entry->truck);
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
    // The stubs read these targets, so set them before the hooks.
    sourceRowTextResume = host->exeBase + 0x7AF5FF;
    sourceRowClickNative = host->exeBase + 0x1F087B;
    sourceRowClickClass16 = host->exeBase + 0x1F08D2;
    sourceRowClickClass17 = host->exeBase + 0x1F08C9;
    sourceRowClickAccept = host->exeBase + 0x1F0C59;
    sourceRowClickReject = host->exeBase + 0x1F0D0B;
    sourceRowLoadResume = host->exeBase + 0x215829;
    // The stubs do not use their trampolines. The one for the click has relative branches.
    static void* unusedText = nullptr;
    static void* unusedClick = nullptr;
    static void* unusedLoad = nullptr;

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
        {0x21A010, "store definition", reinterpret_cast<void*>(&StoreDefinitionDetour),
         reinterpret_cast<void**>(&originalStoreDefinition),
         {0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0xC7, 0x44, 0x24, 0x20, 0xFE, 0xFF, 0xFF, 0xFF}, 15},
        {0x7AF5EF, "source row text", reinterpret_cast<void*>(&sourceRowTextStub), &unusedText,
         {0x66, 0x0F, 0x7E, 0xC9, 0x8D, 0x91, 0x04, 0x06, 0x00, 0x00, 0x8D, 0x99, 0x18, 0x06, 0x00, 0x00}, 16},
        {0x1F086B, "source row click", reinterpret_cast<void*>(&sourceRowClickStub), &unusedClick,
         {0x41, 0x83, 0xFF, 0x16, 0x74, 0x61, 0x41, 0x83, 0xFF, 0x17, 0x74, 0x52, 0x41, 0x8D, 0x47, 0xE8}, 16},
        {0x215817, "load source rows", reinterpret_cast<void*>(&sourceRowLoadStub), &unusedLoad,
         {0x49, 0x8D, 0x9E, 0x78, 0x0F, 0x00, 0x00, 0x48, 0x8B, 0x43, 0x08, 0x48, 0x2B, 0x03, 0x48, 0xC1,
          0xF8, 0x04}, 18},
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

// The click stub calls this each frame while the mouse is on a building, so it does not log. It tells if
// the building can be the source in the row of the slot class.
extern "C" bool acceptsSourceRow(void* world, void* building, int slotClass) noexcept
{
    if (!active || !world || !building) {
        return false;
    }
    const EnabledResource* entry = enabledSet.bySlotClass(slotClass);
    const void* definition = readAt<const void*>(building, kBuildingDefinition);
    if (!entry || !definition) {
        return false;
    }
    void* resource = ResourceGet(world, entry->name);
    if (!resource) {
        return false;
    }
    const auto holds = GameFunction<bool(void*, void*, void*)>(kHolds);
    if (readAt<int>(definition, kDefinitionBuildingType) != kCargoStation) {
        return holds(world, building, resource);
    }
    // As the game does: look at the buildings that connect to the cargo station. It uses connection
    // kind 3 for steel, and also kind 6 for gravel.
    const auto connectedHolds = [&](int kind, bool lastArgument) {
        GameFunction<void(void*, void*, int, int, int, int, bool)>(kConnected)(world, building, kind, 0, 0, 0,
                                                                               lastArgument);
        const auto connected = readAt<PointerVector>(world, kWorldConnected); // The game owns this list.
        return std::any_of(connected.begin, connected.end,
                           [&](void* other) { return holds(world, other, resource); });
    };
    return connectedHolds(3, true) || (entry->truck == TruckType::Dumper && connectedHolds(6, false));
}

// The load stub calls this for a building whose slot count is equal to the count of the definition.
extern "C" bool sourceRowsDiffer(const void* building) noexcept
{
    return active && building && rowsNeedRebuild(building);
}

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
    constexpr auto provideEnd = offsetof(TsmHost, provide) + sizeof(TsmHost::provide);
    if (enabled && tsm->structSize >= provideEnd && tsm->provide) {
        provided = tsm->provide(CONSTRUCTION_RESOURCES_SERVICE, CONSTRUCTION_RESOURCES_API_VERSION, &kService) != 0;
        if (!provided) {
            Log("could not publish the service for other mods");
        }
    }
    return 0;
}

// After the service is published, the result is always 0: an unload leaves a dangling interface.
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
    const auto off = [] {
        const std::scoped_lock lock(requestMutex);
        requests.close();
        return provided ? 0 : 1;
    };
    if (!VerifyBuild()) {
        Log("feature disabled");
        return off();
    }
    // A plugin with an installed hook must stay loaded, so only a failure of the first hook returns 1.
    const int installed = InstallHooks();
    if (installed == 0) {
        return off();
    }
    if (active) {
        Log("%d hooks installed", installed);
        LoadRequestFiles();
    } else {
        off();
    }
    return 0;
}
