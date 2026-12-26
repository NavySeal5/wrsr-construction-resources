// Tests for src/workshop_files.h. They make a small game folder in the build directory.
#include "../src/workshop_files.h"

#include <cstdio>

#pragma comment(lib, "user32.lib")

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

void MakeFolder(const std::wstring& path)
{
    CreateDirectoryW(path.c_str(), nullptr); // It can exist from an earlier run.
}

void WriteText(const std::wstring& path, const std::string& text)
{
    FILE* file = nullptr;
    CHECK(_wfopen_s(&file, path.c_str(), L"wb") == 0);
    if (file) {
        std::fwrite(text.data(), 1, text.size(), file);
        std::fclose(file);
    }
}

} // namespace

int main()
{
    const std::wstring root = absolutePath(L"workshop_test");
    const std::wstring game = root + L"\\common\\game";
    for (const std::wstring& folder :
         {root, root + L"\\common", game, game + L"\\media_soviet", game + L"\\media_soviet\\workshop_wip",
          game + L"\\media_soviet\\workshop_wip\\5", root + L"\\workshop", root + L"\\workshop\\content",
          root + L"\\workshop\\content\\784150", root + L"\\workshop\\content\\784150\\100",
          root + L"\\workshop\\content\\784150\\20"}) {
        MakeFolder(folder);
    }
    const auto items = itemFolders(game);
    CHECK(items.size() == 3);
    if (items.size() == 3) {
        CHECK(items[0] == root + L"\\workshop\\content\\784150\\20");
        CHECK(items[1] == root + L"\\workshop\\content\\784150\\100");
        CHECK(items[2] == game + L"\\media_soviet\\workshop_wip\\5");
    }

    const std::wstring file = root + L"\\request.txt";
    std::string contents;
    WriteText(file, "wood\r\n");
    CHECK(readSmallFile(file, 6, contents) == FileState::Read && contents == "wood\r\n");
    CHECK(readSmallFile(file, 5, contents) == FileState::TooLarge && contents.empty());
    CHECK(readSmallFile(root + L"\\none.txt", 6, contents) == FileState::Missing);
    CHECK(readSmallFile(root, 6, contents) == FileState::Failed); // A folder.
    return failures == 0 ? 0 : 1;
}
