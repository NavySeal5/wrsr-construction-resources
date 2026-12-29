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

1. **Proof (done, replaced by phase 2).** The office looks for an additional resource in the sources that the player
   already assigned to it. No new UI and no save data. First resource: aluminium with an
   open truck.
2. **Separate sources.** The player can assign a source for each additional resource in the
   office window. Each resource has one more slot in the office definition. The game saves
   its class number, so never change the number of a resource.
3. **Bills.** A settings file can add resources to the bills of buildings. Change the
   definition, so that the reconstruction also needs them. Machine replacement has a separate
   bill. See "Wear, reconstruction and machine replacement" in the research.

## Status

Phase 1 works in the game: open trucks deliver aluminium, also from a cargo station. Some
tests are still open. Phase 2 works for aluminium. Version 0.4.0 does the same for any suitable
resource. Deliveries with open, covered and dump trucks work in the game.
Version 0.5.0 detects materials in Workshop building costs at startup. It skips the Banana
Monument demo by default. Settings and other mods can also request materials.
See [For mod authors](docs/for-mod-authors.md).
See [STATUS.md](STATUS.md) for the results and the test list.

In the tested game, world+1450D is 1 and world+C is 0. If world+1450D is 0, the game uses
another dispatcher (15E370) and the hooks for the offices have no effect.

## Layout

- `src/plugin.cpp`: the loader exports, the settings, the game build check and the hooks.
- `src/office_logic.h`: the rules on game memory, for example the source search. It has no
  Windows code and no game calls, so the tests use fake buffers.
- `src/resource_rules.h`: the resource rules. It has no Windows or game code.
- `src/enabled_resources.h`: the requests, the enabled resources and the slot class numbers.
- `src/building_costs.h`, `src/workshop_files.h`: Workshop building declarations and costs.
- `src/source_row.asm`, `src/source_row.h`: the stubs for the hooks inside game functions.
- `include/construction_resources_api.h`: the public interface for other plugins.
- `tests/*_test.cpp`: local tests. The build compiles and runs each file.
- `ConstructionResources.ini`: the default settings.
- `docs/examples/` contains examples for players, Workshop authors and plugin authors.
- `STATUS.md`: build, local test and in-game results.

## Build

Run `./build.ps1`. The output is `build/ConstructionResources.dll`.

Copy the DLL to `D:\SteamLibrary\steamapps\common\SovietRepublic\tesmioloader\plugins` only when
the game is closed. Keep an existing `ConstructionResources.ini` there. Do not edit
`tesmioloader.ini`.

## References

- [Research](docs/research.md) describes the native system and the hook points.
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
