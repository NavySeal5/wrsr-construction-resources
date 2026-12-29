// Find Workshop items and read the costs of their declared buildings. No game code.
#pragma once

#include "building_costs.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <tuple>
#include <vector>

namespace construction_resources {

// Numbers in numeric order, then other names.
inline bool itemOrder(const std::wstring& a, const std::wstring& b)
{
    const auto key = [](const std::wstring& path) {
        const auto leaf = path.substr(path.find_last_of(L'\\') + 1);
        const bool digits = leaf.find_first_not_of(L"0123456789") == std::wstring::npos;
        const auto first = digits ? leaf.find_first_not_of(L'0') : 0;
        const auto value = first == std::wstring::npos ? std::wstring() : leaf.substr(first);
        return std::make_tuple(!digits, digits ? value.size() : 0, value, leaf);
    };
    return key(a) < key(b);
}

inline std::vector<std::wstring> subfolders(const std::wstring& root)
{
    std::vector<std::wstring> found;
    WIN32_FIND_DATAW data;
    const HANDLE search = FindFirstFileW((root + L"\\*").c_str(), &data);
    if (search == INVALID_HANDLE_VALUE) {
        return found;
    }
    do {
        if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && wcscmp(data.cFileName, L".") &&
            wcscmp(data.cFileName, L"..")) {
            found.push_back(root + L'\\' + data.cFileName);
        }
    } while (FindNextFileW(search, &data));
    FindClose(search);
    std::sort(found.begin(), found.end(), itemOrder);
    return found;
}

inline std::wstring absolutePath(const std::wstring& path)
{
    wchar_t full[1024];
    const DWORD length = GetFullPathNameW(path.c_str(), 1024, full, nullptr);
    return length && length < 1024 ? std::wstring(full, length) : path;
}

// The subscribed items, then the local items in workshop_wip.
inline std::vector<std::wstring> itemFolders(const std::wstring& game)
{
    wchar_t setting[MAX_PATH]{};
    GetPrivateProfileStringW(L"tesmioloader", L"workshop_path", L"", setting, MAX_PATH,
                             (game + L"\\tesmioloader\\tesmioloader.ini").c_str());
    std::wstring workshop = setting;
    while (!workshop.empty() && (workshop.back() == L'\\' || workshop.back() == L'/')) {
        workshop.pop_back();
    }
    if (workshop.empty()) {
        workshop = absolutePath(game + L"\\..\\..\\workshop\\content\\784150");
    } else if (!(workshop.size() > 1 && (workshop[1] == L':' || (workshop[0] == L'\\' && workshop[1] == L'\\')))) {
        workshop = absolutePath(game + L'\\' + workshop);
    }
    std::vector<std::wstring> items = subfolders(workshop);
    const std::vector<std::wstring> local = subfolders(game + L"\\media_soviet\\workshop_wip");
    items.insert(items.end(), local.begin(), local.end());
    return items;
}

enum class FileState { Read, Missing, TooLarge, Failed };
constexpr std::size_t kMaxBuildingFileSize = 1024 * 1024;

inline FileState readBuildingFile(const std::wstring& path, std::string& contents)
{
    contents.clear();
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
        return FileState::Failed;
    }
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? FileState::Missing : FileState::Failed;
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0) {
        CloseHandle(file);
        return FileState::Failed;
    }
    if (static_cast<unsigned long long>(size.QuadPart) > kMaxBuildingFileSize) {
        CloseHandle(file);
        return FileState::TooLarge;
    }
    // Most building files contain only a few KiB. Read one extra byte to detect a change.
    std::string buffer(static_cast<std::size_t>(size.QuadPart) + 1, '\0');
    std::size_t total = 0;
    bool ok = true;
    while (total < buffer.size()) {
        DWORD read = 0;
        if (!ReadFile(file, buffer.data() + total, static_cast<DWORD>(buffer.size() - total), &read, nullptr)) {
            ok = false;
            break;
        }
        if (read == 0) {
            break;
        }
        total += read;
    }
    CloseHandle(file);
    if (!ok || total != buffer.size() - 1) {
        return FileState::Failed;
    }
    buffer.pop_back();
    contents = std::move(buffer);
    return FileState::Read;
}

inline bool itemDirectory(const std::wstring& path)
{
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return (attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == FILE_ATTRIBUTE_DIRECTORY;
}

// Building names can include subfolders. Only read files inside the declared item.
inline std::wstring buildingFile(const std::wstring& item, std::string_view folder)
{
    if (folder.empty() || folder.size() >= MAX_PATH || folder.find_first_of(":*?\"<>|") != std::string_view::npos ||
        folder.find('\0') != std::string_view::npos) {
        return {};
    }
    wchar_t buffer[MAX_PATH];
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, folder.data(), static_cast<int>(folder.size()),
                                         buffer, MAX_PATH);
    if (!size) {
        return {};
    }
    std::wstring path = item;
    std::wstring_view rest(buffer, size);
    for (;;) {
        const auto slash = rest.find_first_of(L"/\\");
        const auto part = rest.substr(0, slash);
        if (part.empty() || part.back() == L'.' || part.back() == L' ') {
            return {};
        }
        path += L'\\';
        path += part;
        if (!itemDirectory(path)) {
            return {};
        }
        if (slash == std::wstring_view::npos) {
            return path + L"\\building.ini";
        }
        rest.remove_prefix(slash + 1);
    }
}

// Steam can give the demo a different item number. Also recognise its exact title.
inline bool isBananaDemo(const std::wstring& item, std::string_view manifest)
{
    if (item.ends_with(L"\\9100000051")) {
        return true;
    }
    bool demo = false;
    building_files::declarations(manifest, "$ITEM_NAME", [&](std::string_view line) {
        demo = building_files::token(line) == "Construction Resources - Banana Monument";
    });
    return demo;
}

// The game can load an office before it loads a building that needs a new material.
// Read the declared buildings before the first definition fixes the set of source rows.
template <class Visit, class Report>
void scanBuildingCosts(const std::wstring& item, bool excludeBananaMonument, Visit visit, Report report)
{
    if (!itemDirectory(item)) {
        return;
    }
    std::string manifest;
    const auto state = readBuildingFile(item + L"\\workshopconfig.ini", manifest);
    if (state != FileState::Read) {
        if (state != FileState::Missing) {
            report("workshopconfig.ini", state);
        }
        return;
    }
    const bool excludeDemo = excludeBananaMonument && manifest.find("BananaMonument") != std::string::npos &&
        isBananaDemo(item, manifest);
    forEachBuilding(manifest, [&](std::string_view folder) {
        if (excludeDemo && folder == "BananaMonument") {
            return;
        }
        const auto path = buildingFile(item, folder);
        std::string building;
        const auto result = path.empty() ? FileState::Failed : readBuildingFile(path, building);
        if (result == FileState::Read) {
            forEachAdditionalCost(building, visit);
        } else {
            report(folder, result);
        }
    });
}

} // namespace construction_resources
