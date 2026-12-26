// Finds the item folders of the mods and reads a small file in them. No game code.
#pragma once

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

inline FileState readSmallFile(const std::wstring& path, std::size_t limit, std::string& contents)
{
    contents.clear();
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? FileState::Missing : FileState::Failed;
    }
    std::string buffer(limit + 1, '\0');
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
    if (!ok) {
        return FileState::Failed;
    }
    if (total > limit) {
        return FileState::TooLarge;
    }
    buffer.resize(total);
    contents = std::move(buffer);
    return FileState::Read;
}

} // namespace construction_resources
