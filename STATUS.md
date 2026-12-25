# Status

Construction Resources 0.2.1. Phase 1: aluminium with open trucks.

| Item | State |
|---|---|
| Build | `./build.ps1` compiles with `/W4 /WX`. No warnings. |
| Local tests | `resource_rules_test` and `office_logic_test` pass. They use fake game memory. |
| Hook bytes | The bytes and the instruction boundaries match `SOVIET64.exe` 1.2.0.9. |
| Installation | 0.2.1 is installed (2026-12-25). The settings were kept. |
| In-game results, 0.2.0 | Failed on 2026-12-25. All 5 hooks installed and aluminium was in the material list, but no truck took aluminium. |
| In-game results, 0.2.1 | The owner reports that aluminium arrives (2026-12-25). A read of the running game shows 7 hooks installed, a site with 10.0 of 10 t aluminium, and the cargo station as the source of both offices. |
| Not tested | Completion with workers only, an empty source, the office windows, save and load during a delivery, a load without the plugin, wear and reconstruction. |

Causes of the failure of 0.2.0, found in the running game and in the disassembly:

1. 16D550 makes the material list for the parked trucks. For open trucks it uses fixed
   positions (steel, bricks, prefabpanels, boards). 0.2.1 adds aluminium and also limits the
   vehicle choice (16E490) to open trucks.
2. The source search refused a cargo station, because 446320 is false for building type 0.
   0.2.1 accepts a station that lists aluminium in its storage groups.

## First in-game test

Use a disposable republic.

1. Start the game. The loader log must show `construction-resources 7 hooks installed`.
2. Build "Aluminium test storage". Assign an office with an open truck to the site. Assign an open storage
   that holds aluminium as a source of the office, for example as the steel source. Test a storage and a cargo station.
3. The log must show `added aluminium to the construction materials`.
4. Check that a truck loads aluminium, unloads it at the site and returns.
5. Check that workers and the other materials still arrive, and that the building completes.
6. Remove the aluminium from the storage. Check that the site waits and other sites continue.
7. Open the construction office windows. Check the material icons.
8. Save during a delivery and load again. Then load without the plugin.
9. Build something with only native materials. The behaviour must not change.

## Test building

The base game has no building with an aluminium cost in `buildings_types`. The local item
`9100000050` adds "Aluminium test storage". It is the native open storage with less steel and
`$COST_RESOURCE aluminium 10` in its second stage. `./stage-test-mod.ps1` copies it to
`media_soviet/workshop_wip` in the game folder. It is for local tests only. Do not publish it.
