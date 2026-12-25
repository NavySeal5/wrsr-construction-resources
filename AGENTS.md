# AGENTS.md

Guidance for coding agents that work in this repository.

## Main idea

Construction Resources is a TesmioLoader plugin for Workers & Resources: Soviet Republic.
It lets normal construction offices deliver more materials to construction sites, for
example aluminium.

In the native game, a building bill can contain any resource. The site can also receive and
use any resource. Only the construction office is limited. Its code contains fixed lists of
ten names: workers, gravel, asphalt, concrete, steel, bricks, boards, prefabpanels,
mcomponents and ecomponents. The plugin adds the missing resources to the work of the
office. It does not replace the construction system.

## Scope

The plugin supports only resources for the truck types that an office already uses:

| Truck type | Transport class | Native construction resources | Examples of additional resources |
|---|---|---|---|
| Covered | 0 | mcomponents, ecomponents | plastics, eletronics, chemicals, fabric, explosives, food |
| Open | 1 | steel, bricks, boards, prefabpanels | aluminium, wood, yellowcake |
| Dumper | 2 (`GRAVEL`) | gravel, asphalt | rawgravel, coal, iron, bauxite, uranium |
| Concrete mixer | 8 | concrete | None in the native game |

- Read the transport class from the resource record at run time: the capacity factor at
  +CC + class * 20 (hexadecimal) is more than 0. Do not make a new fixed list of names.
  Then resources from other mods also work.
- Ignore a class if its flag at +1C in the class block is set. This flag marks a secondary
  class, for example `livestock` in covered trucks.
- Out of scope: resources that need tank, cement, livestock, cooler, nuclear or other truck
  types. Examples are oil, bitumen, cement, alumina, meat and water. Workers, electricity,
  heat, vehicles and trains are also out of scope.
- Waste (transport class 11 hexadecimal) is out of scope at first. The office has separate
  native rules for it.
- Helicopter offices and rail offices are out of scope at first.

## Design rules

- Keep the native behaviour for the ten native resources. Change the result only for
  additional resources. If a check fails, call the original function.
- Use one function to find the source of an additional resource. The stock test, the
  distance score and the dispatch must use the same source.
- Do not append source slots to the office at +F78. The game sets this list to its original
  length on load.
- Do not add a null resource to a bill. The game crashes when it calculates the progress.
- Do not change game files. To change the bill of a native building, change its definition in
  memory from the settings of this plugin.

## Phases

1. **Proof.** The office looks for an additional resource in the sources that the player
   already assigned to it. No new UI and no save data. First resource: aluminium with an
   open truck.
2. **Separate sources.** The player can assign a source for each additional resource in the
   office window. Save the assignments in a companion file.
3. **Bills.** A settings file can add resources to the bills of buildings. Change the
   definition, so that the reconstruction also needs them. Machine replacement has a separate
   bill. See "Wear, reconstruction and machine replacement" in the research.

## Status

A plugin skeleton exists. It checks the game build and installs no hooks. The research is a static analysis. Nothing was tested in the game.
Before you write the hooks for phase 1:

- Read "Recommended extension" in the research. Hook the active dispatcher (15F580), not
  the older one (10F3B0).
- Confirm in a running game that world+1450D is 1 and world+C is 0.
- Replace the addresses in `kPatterns` in `src/plugin.cpp`. Four of them (107A00, 106AA0,
  107280, 106120) belong to the older dispatcher.

## Layout

- `src/plugin.cpp`: the loader exports, the settings and the game build check.
- `src/resource_rules.h`: the resource rules. It has no Windows or game code.
- `tests/*_test.cpp`: local tests. The build compiles and runs each file.
- `ConstructionResources.ini`: the default settings.
- `STATUS.md`: build, local test and in-game results.

## Build

Run `./build.ps1`. The output is `build/ConstructionResources.dll`.

Copy the DLL to `D:\SteamLibrary\steamapps\common\SovietRepublic\tesmioloader\plugins` only when
the game is closed. Keep an existing `ConstructionResources.ini` there. Do not edit
`tesmioloader.ini`.

## References

- [Research](docs/research.md): how the native system works, hook points and the first test.
- `C:\Users\me\.codex\WRSR-MODDING-GUIDELINES.md`: read it before you change this mod.
- `D:\dev\wrsr-disassembly\README.md`: the shared index of game systems. Update it when you
  find or correct a system.

## Working rules

- Use ASD-STE100 for prose.
- Target: game 1.2.0.9, Steam build 26953348, TesmioLoader API 4. Check the bytes at each
  address before you install a hook. If a check fails, disable the feature and log the reason.
- Other mods use some of the same functions. Modular Building Framework hooks 216300. Keep
  the call chain.
- Agents cannot start the game. The owner does the tests in a disposable republic. Report
  build, local test and in-game results separately.
- Keep the repository private. Get the owner's approval before a publication.
