# Research: construction resources in the native game

Status: static analysis on 2026-12-25 of game version 1.2.0.9 (`SOVIET64.exe` SHA-256
`3eb4649c01c6...`). No in-game test was done. Addresses are RVAs in hexadecimal. See the
[shared disassembly](/D:/dev/wrsr-disassembly/README.md). *Report* marks a claim from a
subagent that the final review did not check again.

## Result

There is no central list of construction resources. The bill of a building accepts any
resource. The construction office does not. Its functions contain separate lists with
the same ten names: workers, gravel, asphalt, concrete, steel, bricks, boards,
prefabpanels, mcomponents and ecomponents.

| Layer | Any resource? | Evidence |
|---|---|---|
| `$COST_RESOURCE <name> <amount>` in a building file | Yes | 12BDFD |
| `$COST_RESOURCE_AUTO <profile>` | No. The profiles are fixed in the code | 136BE0 |
| Copy of the bill from the definition to the building | Yes | 150420, 21C180 |
| Purchase with money | Yes. The segment price adds each bill item. The building purchase does the same (report) | 3E3470, 15C080 |
| **Construction office: source, truck selection, dispatch** | **No** | See below |
| Unload at the site | Yes. Finds the bill item by resource pointer | 4444C0 |
| Construction progress | Yes. Reads each bill item. Stage kind 8 also looks for asphalt in the paver | 1719A0 |
| Save and load of the bill | Yes. Saves the resource name | 209D40, 20D6E0 |
| Match between an office and a site | Partial. Ignores an unknown resource | 216300, 217530 |
| Demolition waste | Fallback to one waste type | 1AEF90 |

## The office in detail

1. `$RESOURCE_SOURCE_*` in the office file makes source slots at definition +3D0. The
   building copy is at +F78: { source building, class }. The classes are WORKERS 0, OPEN 1
   (steel only), GRAVEL 2, CONCRETE 3, ASPHALT 4, COVERED 5 (mcomponents), OPEN_BRICKS 7,
   OPEN_BOARDS 8, OPEN_PANELS 9 and COVERED_ELECTRO 10.
2. When the player clicks a source, 1EFAD0 tests it against the names of each empty slot.
3. For each office, 10B3B0 makes ten "source has stock" flags. The stock test 171580 is
   generic.
4. 107A00 makes the list of resources for each truck from its transport class
   (vehicle definition +8650). Open trucks get bricks, steel, boards and prefabpanels.
   Covered trucks get mcomponents and ecomponents.
5. 109420 matches the bill to these lists. 106AA0 then asks if the office has a source.
   It returns false for an unknown resource.
6. 107280 calculates the distance score. It returns 0 for an unknown resource (report).
7. 106120 sends the truck. It writes the resource pointer into the order of the truck. For
   an unknown resource, it returns and does nothing.

Aluminium has the capacity factor 1.0 for open trucks, the same as steel. Thus the truck
can carry it, but steps 2, 4, 5, 6 and 7 stop it. A site that needs aluminium accepts an
office, and then waits. A purchase with money can complete it.

Helicopters use more lists: 106D70, 68C4A0, 68C9D0 and 68C7E0.

## Limits that a design must obey

- A slot holds one source. If two slots have the same class, the office uses the last one.
- On load, the game sets the slot list to the length in the definition (2157F0). Do not
  append slots to +F78. Keep additional sources in a companion file.
- ResourceGet returns null for an unknown name. `$COST_RESOURCE` stores this null, and the
  progress code (1729BA) reads it without a check. This causes a crash. The same applies
  to a save with a mod resource after the player removes that mod.
- Vanilla resources, for example aluminium, stay valid in a save without the plugin.
- Workers, electricity, heat, vehicles and trains are not cargo. Exclude them.

## Recommended extension

Use a small plugin. Keep the game behaviour for the ten native resources. Add behaviour
only for the others.

| Step | Hook | Change |
|---|---|---|
| 1 | 107A00 | Add each additional resource that the transport class of the truck can carry (resource +CC + class * 20 is more than 0, and the flag at +1C of the class block is not set) |
| 2 | 106AA0 | For an additional resource, find a source and test its stock with 171580 |
| 3 | 107280 | Calculate the score with that source |
| 4 | 106120 | Send the truck to that source with the resource pointer |
| 5 | 216300, 216AF0, 217530 | Later: refuse an office that cannot supply the resource |
| 6 | Helicopter functions, 1AEF90 | Later: helicopters and correct waste |

Use one function for the source in steps 2, 3 and 4, so that they always agree.

**Phase 1, no new UI and no save data.** Look for the resource in all sources that the
player already assigned to the office. An open storage with steel and aluminium then
supplies both. The native test 446320 always accepts building type 14 as a source.

**Phase 2, separate sources.** Add a source list for additional resources to the office
window. Save office ID, resource name and source ID in the companion file.

**Truck types.** The project supports only resources for covered, open, dumper and concrete
trucks. The office already uses these truck types. See the scope in
[AGENTS.md](../AGENTS.md#scope).

To give a vanilla building an aluminium cost, change the bill of the definition in memory
(+378) after the load, from a plugin settings file. Do not change the game files.

Modular Building Framework has its own limit of nine names in `[ModuleInstallation]`. That
limit does not come from the game.

## Transport classes of the native resources

Source: resource table 2BDDF0. An asterisk marks a native construction resource.

| Class | Resources |
|---|---|
| Covered (0) | mcomponents\*, ecomponents\*, plants, chemicals, fabric, alcohol, food, clothes, plastics, eletronics, explosives. `livestock` has the secondary flag |
| Open (1) | steel\*, bricks\*, boards\*, prefabpanels\*, aluminium, wood, yellowcake, waste_plastic |
| Gravel (2) | gravel\*, asphalt\*, rawgravel, coal, rawcoal, iron, rawiron, bauxite, rawbauxite, uranium, waste_gravel, waste_steel, waste_aluminium |
| Concrete (8) | concrete\* |

`fertiliser` showed only the waste class in this analysis. Check it at run time.

## First native test

1. Make a test building with `$COST_RESOURCE aluminium 10` in a mod folder.
2. Without the plugin, assign an office. The expected result is that no truck brings
   aluminium. Then complete the building with money.
3. With phase 1, assign an open storage that holds steel and aluminium. Check that one
   truck loads aluminium, unloads it and that the progress continues.
4. Save during delivery. Load with the plugin, and then without it.
5. Repeat with only native resources. The behaviour must not change.

## Not known

- The exact code that loads the truck at the source. It appears to use the general truck
  order, and we found no list of construction names in it.
- The structure of the vehicle groups in 107A00 is only partly decoded. A group has 30
  bytes (hex): a vector of vehicles at +0 and a vector of resources at +18.
- Construction by rail, and the machines that build roads and tracks.
