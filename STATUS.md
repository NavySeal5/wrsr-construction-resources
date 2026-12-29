# Status

Construction Resources 0.4.0. Any suitable resource can be enabled by its name. Each one has a source row in the office window.

| Item | State |
|---|---|
| Build | `./build.ps1` compiles with `/W4 /WX`. No warnings. |
| Local tests | All six tests passed on 2026-12-29. The startup test uses the built DLL and a test host. It checks that a failed build check stops all requests and leaves no resources enabled. |
| Startup checks | The file hash, the bytes of all seven required game functions and the bytes at all 11 hook locations matched the installed game file on 2026-12-29. The plugin now stops before it installs hooks if a required function fails its check. |
| Hook bytes | The bytes and the instruction boundaries match `SOVIET64.exe` 1.2.0.9. |
| Installation | The local DLL matches the 0.4.0 build from 2026-12-29. The settings did not change. The local test item 9100000050 with its four buildings requests aluminium, wood, chemicals and coal. |
| In-game results, 2026-12-29 | No in-game test of the startup changes. The results below apply to earlier builds. |
| In-game results, 0.2.0 | Failed on 2026-12-25. All 5 hooks installed and aluminium was in the material list, but no truck took aluminium. |
| In-game results, 0.2.1 | The owner reports that aluminium arrives (2026-12-25). A read of the running game shows 7 hooks installed, a site with 10.0 of 10 t aluminium, and the cargo station as the source of both offices. |
| Reconstruction, 0.2.1 | The owner reports that it works (2026-12-25). A read of the running game shows a test storage with 57% wear and an active reconstruction (stage kind 12 hex). Its bill has 3.0 t of aluminium, all delivered, and 9.8 of 26.9 workdays are done. All amounts agree with the formula in `docs/research.md`: 0.3 of the materials and 0.2 of the workdays, last stage first. The end of the repair was not read. |
| In-game results, 0.3.0 | The owner reports that the source row works (2026-12-25). The loader log shows 10 hooks installed and the row added. The owner did not say which steps of the list below were done. |
| In-game results, 0.4.0 | The owner reports that all deliveries of the test buildings work (2026-12-26): wood with open trucks, chemicals with covered trucks and coal with dump trucks. The loader log shows 11 hooks installed and eight enabled resources, four from the settings and four from the request file of the test item. Only the source in the row of a resource can supply it. |
| Not tested | A changed set of resources with the same number of rows, save and load during a delivery, a load without the plugin, an empty source, completion with workers only, the waste removal of a demolition with waste_plastic enabled, a resource of another mod, a request from a DLL, the window with all resources enabled. The owner did not report on these. |

Causes of the failure of 0.2.0, found in the running game and in the disassembly:

1. 16D550 makes the material list for the parked trucks. For open trucks it uses fixed
   positions (steel, bricks, prefabpanels, boards). 0.2.1 adds aluminium and also limits the
   vehicle choice (16E490) to open trucks.
2. The source search refused a cargo station, because 446320 is false for building type 0.
   0.2.1 accepts a station that lists aluminium in its storage groups.

## Test of the generic version (0.4.0)

Use a copy of the save.

1. Keep all resources at 0. The loader log must show `11 hooks installed` and
   `enabled resources: aluminium, wood, chemicals, coal`, because the test item requests them.
   The log also shows each resource that is 1 in the settings.
   An old save must keep its aluminium source.
2. The office must show one row for each of them. The texts are "Open Storage/Factory" for
   aluminium and wood, "Warehouse/Factory" for chemicals and "Aggregate storage" for coal.
3. Assign a source to each row. A row must refuse a building that cannot hold its resource.
4. Build the wood, chemicals and coal test storages. The office needs an open truck, a covered
   truck and a dump truck. Check the delivery, the workers and the completion.
5. Set `food = 1`, restart, assign a food source and save. Then set `food = 0` and `plants = 1`
   and load the save. The food row must become a crops row without a source. All other sources
   must stay.
6. Enable waste_plastic and demolish a building. The removal of its waste must work as before.
7. Set all resources to 1. Check that the office window is still usable.
8. Set a wrong name in `ExtraResources`. The log must show `refused: unknown resource`.
9. Enable a resource of another mod.

## Test of the source row

Use a copy of the save. The game stores the new row in the save.

1. The loader log must show `11 hooks installed` and `added the source rows to the construction offices`.
2. Load the copy. The office window must show the row "Aluminum", "Open Storage/Factory",
   "nothing assigned". The other sources must not change.
3. Select the row and click a source. Test an open storage, a cargo station with an aluminium
   storage, and a building that cannot hold aluminium. The game must refuse the last one.
4. Assign a source without a selected row. The game must also fill the aluminium row.
5. Set a source with aluminium in the row. Trucks must use only this source.
6. Remove the aluminium from that source. The site must wait, also if another source has aluminium.
7. Clear the row. No truck must take aluminium, also if the steel source has aluminium.
8. Copy the sources to a second office. The aluminium row must also be copied.
9. Build a new office. It must have the row. Rail and helicopter offices must not have it.
10. Demolish the source building. The row must become empty.
11. Save and load. The row must keep its source.
12. Load that save without the plugin. The row must disappear and the other sources must stay.

## First in-game test

Use a disposable republic.

1. Start the game. The loader log must show `construction-resources 11 hooks installed`.
2. Build "Aluminium test storage". Assign an office with an open truck to the site. Assign an open storage
   that holds aluminium in the aluminium row of the office. Test a storage and a cargo station.
3. The log must show `added aluminium to the construction materials`.
4. Check that a truck loads aluminium, unloads it at the site and returns.
5. Check that workers and the other materials still arrive, and that the building completes.
6. Remove the aluminium from the storage. Check that the site waits and other sites continue.
7. Open the construction office windows. Check the material icons.
8. Save during a delivery and load again. Then load without the plugin.
9. Build something with only native materials. The behaviour must not change.

## Test buildings

The local item `9100000050` has four test storages. Each one is the native open storage with less
steel and one additional cost of 10 t in its second stage: aluminium, wood, chemicals or coal.
The item requests these four resources in `construction_resources.txt`. `./stage-test-mod.ps1`
copies the item to `media_soviet/workshop_wip` in the game folder. It is for local tests only.
Do not publish it.
