// Tests for src/workshop_files.h. They make a small game folder in the build directory.
#include "../src/workshop_files.h"
#include "../src/enabled_resources.h"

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

void TestBuildings(const std::vector<std::wstring>& items)
{
    const auto& subscribed = items[0];
    const auto& local = items[2];
    MakeFolder(subscribed + L"\\WaterworksDamTimber");
    MakeFolder(subscribed + L"\\WaterworksDamPlanks");
    MakeFolder(subscribed + L"\\unused");
    WriteText(subscribed + L"\\workshopconfig.ini",
              "\xEF\xBB\xBF" "$OBJECT_BUILDING WaterworksDamTimber\r\n"
              "$OBJECT_BUILDING WaterworksDamPlanks\r\n$END\r\n$OBJECT_BUILDING unused\r\n");
    WriteText(subscribed + L"\\WaterworksDamTimber\\building.ini",
              "$COST_WORK SOVIET_CONSTRUCTION_GROUNDWORKS 0.0\r\n"
              "$COST_RESOURCE workers 31\r\n$COST_RESOURCE gravel 11\r\n$COST_RESOURCE wood 5\r\n"
              "$COST_WORK SOVIET_CONSTRUCTION_PANELS_LAYING 1.0\r\n$COST_RESOURCE boards 13\r\nend");
    WriteText(subscribed + L"\\WaterworksDamPlanks\\building.ini", "$COST_RESOURCE boards 5");
    WriteText(subscribed + L"\\unused\\building.ini", "$COST_RESOURCE oil 6");
    MakeFolder(local + L"\\buildings");
    MakeFolder(local + L"\\buildings\\Roof Frame");
    MakeFolder(local + L"\\big");
    WriteText(local + L"\\workshopconfig.ini",
              "$OBJECT_VEHICLE van\n# $OBJECT_BUILDING missing\n$OBJECT_BUILDING ../5\n"
              "$OBJECT_BUILDING big\n$OBJECT_BUILDING buildings\n$OBJECT_BUILDING \"buildings/Roof Frame\"\n");
    WriteText(local + L"\\big\\building.ini", std::string(kMaxBuildingFileSize + 1, ' '));
    WriteText(local + L"\\buildings\\Roof Frame\\building.ini",
              "$COST_RESOURCE wood 6\n$COST_RESOURCE chemicals 1\n$COST_RESOURCE fabric .25");
    CHECK(buildingFile(local, "buildings\\Roof Frame") == local + L"\\buildings\\Roof Frame\\building.ini");
    for (const char* path : {"../5", "buildings\\..\\big", "/big", "C:\\big", "//host/big", "big."}) {
        CHECK(buildingFile(local, path).empty());
    }

    Requests requests;
    std::vector<FileState> errors;
    for (const auto& item : items) {
        const auto origin = item == local ? "local" : "subscribed";
        scanBuildingCosts(item, true, [&](std::string_view name) { requests.detect(name, origin); },
                          [&](std::string_view, FileState state) { errors.push_back(state); });
        if (item == subscribed) {
            CHECK(requests.contains("wood") && requests.ordered().size() == 1);
        }
    }
    CHECK((errors == std::vector<FileState>{FileState::Failed, FileState::TooLarge, FileState::Missing}));
    CHECK(requests.contains("wood") && requests.contains("chemicals") && requests.contains("fabric"));
    const auto combined = requests.ordered();
    CHECK(combined.size() == 3 && combined[0].origin == "subscribed" && combined[1].origin == "local");
}

void TestDemoExclusion(const std::wstring& root)
{
    const auto demo = root + L"\\3865869776";
    const auto other = root + L"\\888";
    for (const auto& item : {demo, other}) {
        MakeFolder(item);
        MakeFolder(item + L"\\BananaMonument");
        WriteText(item + L"\\BananaMonument\\building.ini", "$COST_RESOURCE food 5\n$COST_RESOURCE bauxite 5");
        WriteText(item + L"\\workshopconfig.ini", "$OBJECT_BUILDING BananaMonument\n$END");
    }
    Requests requests;
    requests.setting("food", true);
    const auto scan = [&](const std::wstring& item, bool exclude) {
        scanBuildingCosts(item, exclude, [&](std::string_view name) { requests.detect(name, "building"); },
                          [](std::string_view, FileState) { CHECK(false); });
    };
    scan(demo, true);
    CHECK(requests.contains("food") && !requests.contains("bauxite"));
    scan(other, true);
    CHECK(requests.contains("bauxite")); // A different item can use the same folder name.

    requests = {};
    scan(demo, false);
    CHECK(requests.contains("food") && requests.contains("bauxite"));

    requests = {};
    WriteText(other + L"\\workshopconfig.ini", "$OBJECT_BUILDING BananaMonument\n"
              "$ITEM_NAME \"Construction Resources - Banana Monument\"\n$END");
    scan(other, true);
    CHECK(requests.ordered().empty());
    scan(other, false);
    CHECK(requests.contains("food") && requests.contains("bauxite"));

    requests = {};
    MakeFolder(demo + L"\\BananaMonumentWorkshop");
    WriteText(demo + L"\\BananaMonumentWorkshop\\building.ini", "$COST_RESOURCE wood 1");
    WriteText(demo + L"\\workshopconfig.ini",
              "$OBJECT_BUILDING BananaMonument\n$OBJECT_BUILDING BananaMonumentWorkshop\n$END");
    scan(demo, true);
    CHECK(requests.contains("wood") && requests.ordered().size() == 1);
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
        TestBuildings(items);
    }
    TestDemoExclusion(root);

    const std::wstring file = root + L"\\building.ini";
    std::string contents;
    const std::string ini(kMaxBuildingFileSize, ' ');
    WriteText(file, ini);
    CHECK(readBuildingFile(file, contents) == FileState::Read && contents == ini);
    WriteText(file, ini + "\n");
    CHECK(readBuildingFile(file, contents) == FileState::TooLarge && contents.empty());
    CHECK(readBuildingFile(root + L"\\none.ini", contents) == FileState::Missing);
    CHECK(readBuildingFile(root, contents) == FileState::Failed); // A folder.
    return failures == 0 ? 0 : 1;
}
