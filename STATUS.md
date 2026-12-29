# Status

Construction Resources 0.5.1 identifies the Banana Monument by Steam item number
`3865869776`. The plugin skips the demo by default, even when the local copy
and the subscription have different titles.

| Item | State |
|---|---|
| Build | `./build.ps1` compiles with `/W4 /WX`. No warnings. |
| Local tests | All seven tests passed on 2026-12-29. The startup test uses the built DLL and a test host. It checks that a failed build check stops all requests and leaves no resources enabled. |
| Building costs, 0.5.0 | Local tests cover declared buildings in both Workshop folders, repeated costs, invalid quantities, unsupported materials and the 64-row limit. Explicit requests keep priority. |
| Local scan, 0.5.1 | The scanner checked 132 item folders, including the subscription and the local copy. With default settings it found only wood for Waterworks. With `ExcludeBananaMonument = 0` it also found all six demo materials. It skipped one missing building folder in another item. |
| Waterworks 0.14.24-dev | The Quick suite passed. The test host checked wood at placement without an API request. The planks recipe worked without the service. The scanner found wood in the packaged timber dam. |
| Hook test | A test host checks the report after a hook fails. It also checks a successful hook, a missing or older service, and a service that cannot show the report. |
| Local DLL test, 0.4.0, 2026-12-29 | All 24 cases passed with a TesmioLoader API 4 test host and the game 1.2.0.9 file. The host simulated success and a failure at each of the 11 hooks, with and without Vanilla UI Extender 1.26.5. Each failure gave one log entry from Construction Resources. With the extender, each failure also gave one problem report. |
| Startup checks | The file hash, the bytes of all seven required game functions and the bytes at all 11 hook locations matched the installed game file on 2026-12-29. The plugin now stops before it installs hooks if a required function fails its check. |
| Hook bytes | The bytes and the instruction boundaries match `SOVIET64.exe` 1.2.0.9. |
| Two copies, 0.5.1 | A separate test used the updated package in both Workshop folders. The scanner skipped both copies by default. With the demo enabled, the scanner found each of the six materials once. |
| Workshop staging | The local folder and `workshopconfig.ini` use Steam item `3865869776`. All 17 files matched the test package. The SHA-256 of the staged DLL matched the 0.5.1 build. |
| Staging tests | The script created a new item and updated an existing item. It kept the title and visibility. It changed the existing description and preview only with the applicable switches. A second run gave the same files. |
| In-game results, 2026-12-29 | The owner tested 0.5.0 before the initial upload. Version 0.5.1 has local tests only. |
| In-game results, 0.2.0 | Failed on 2026-12-25. All 5 hooks installed and aluminium was in the material list, but no truck took aluminium. |
| In-game results, 0.2.1 | On 2026-12-25, the owner confirmed delivery of aluminium. The game had 7 hooks installed. Both offices used the same cargo station. The site received all 10 t of aluminium. |
| Reconstruction, 0.2.1 | On 2026-12-25, a reconstruction at 57% wear received all 3 t of aluminium. Work progress was 9.8 of 26.9 workdays. These quantities agree with the formula in [Research](docs/research.md). The check did not cover completion of the repair. |
| In-game results, 0.3.0 | The owner reports that the source row works (2026-12-25). The loader log shows 10 hooks installed and the row added. The owner did not say which steps of the list below were done. |
| In-game results, 0.4.0 | On 2026-12-26, the owner confirmed deliveries of wood by open truck, chemicals by covered truck and coal by dump truck. The loader log showed 11 hooks and eight enabled resources. Four came from the settings and four from the test mod. Each delivery used the source in the applicable row. |
| Not tested | A changed set of resources with the same number of rows, save and load during a delivery, a load without the plugin, an empty source, completion with workers only, the waste removal of a demolition with waste_plastic enabled, a resource of another mod, a request from a DLL, the window with all resources enabled. The owner did not report on these. |

The build uses `vanilla_ui_extender_api.h` from Vanilla UI Extender 1.20 or later.
The default folder is `../wrsr-vanilla-ui-extender/include`. To use a different
folder, set `-UiSdkDirectory` when you run `./build.ps1`. The extender DLL is optional.

Causes of the failure of 0.2.0, found in the running game and in the disassembly:

1. 16D550 makes the material list for the parked trucks. For open trucks it uses fixed
   positions (steel, bricks, prefabpanels, boards). 0.2.1 adds aluminium and also limits the
   vehicle choice (16E490) to open trucks.
2. The source search refused a cargo station, because 446320 is false for building type 0.
   0.2.1 accepts a station that lists aluminium in its storage groups.

## Test of automatic detection (0.5.0)

Use a disposable republic and the updated Waterworks DLL and dam item.

1. Keep `Enabled = 1` and `wood = 0`. Install the dam item.
2. Start the game. Check for `wood enabled by building.ini in item 9100000345` in the
   loader log. This is the local Waterworks item number.
3. Check that the road construction office has one Wood row. Assign an open truck
   and a source with wood. Use a separate source for boards.
4. Place a timber dam with **Logs + planks**. Check the wood delivery against the
   dam estimate. The estimate sets the final quantity.
5. In a separate test without Construction Resources, check that **Planks only**
   remains available.

## Test of the generic version (0.4.0)

Use a copy of the save.

1. Keep `Enabled = 1` and the default resource settings. Start the game.
   The loader log must show `11 hooks installed`. If no mod requests a resource,
   the log must also show `no resource is enabled`.
2. Enable the materials that the site needs. Restart the game. Check the
   `enabled resources:` line and the source row for each material.
   An old save must keep its aluminium source if aluminium is enabled.
3. Assign a source to each row. A row must refuse a building that cannot hold its resource.
4. Assign a suitable truck and a source for each material. Check deliveries
   when the site reaches the applicable stage. Check that workers arrive
   and that construction finishes.
5. Set `food = 1`, restart, assign a food source and save. Then set `food = 0` and `plants = 1`
   and load the save. The food row must become a crops row without a source. All other sources
   must stay.
6. Enable waste_plastic and demolish a building. The removal of its waste must work as before.
7. Set all resources to 1. Check that the office window is still usable.
8. Set a wrong name in `ExtraResources`. The log must show `refused: unknown resource`.
9. Enable a resource of another mod.

## Test of the source row

Use a copy of the save. Set `aluminium = 1` and restart the game.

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

## Delivery of aluminium

Use a disposable republic with a construction stage that requires aluminium.

1. Enable aluminium and restart the game. The loader log must show `construction-resources 11 hooks installed`.
2. Assign an office with an open truck to the site. Select an open storage
   with aluminium in the aluminium row. Repeat the check with a cargo station.
3. The log must show `added aluminium to the construction materials`.
4. Check that a truck loads aluminium, unloads it at the site and returns.
5. Check that workers and the other materials still arrive, and that the building completes.
6. Remove the aluminium from the storage. Check that the site waits and other sites continue.
7. Open the construction office windows. Check the material icons.
8. Save during a delivery and load again. Then load without the plugin.
9. Build something with only native materials. The behaviour must not change.
