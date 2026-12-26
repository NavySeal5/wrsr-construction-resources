# Research: construction resources in the native game

Status: static analysis on 2026-12-25 of game version 1.2.0.9 (`SOVIET64.exe` SHA-256
`3eb4649c01c6...`). No in-game test was done. Addresses are RVAs in hexadecimal. See the
[shared disassembly](/D:/dev/wrsr-disassembly/README.md). *Report* marks a claim from a
subagent that the final review did not check again.

## Result

The bill of a building accepts any resource. The construction office does not. The active
office code uses a central list of nine materials at world+C338 (gravel, asphalt, concrete,
steel, bricks, prefabpanels, boards, mcomponents, ecomponents) and handles workers
separately. Some functions also use fixed positions in this list.

**Correction, 2026-12-25.** The first version of this document said that no central list
exists, and it recommended hooks in 107A00, 106AA0, 107280 and 106120. Those functions
belong to an older dispatcher that is off by default. Hooks there would have no effect in a
normal game. See the [shared index](/D:/dev/wrsr-disassembly/README.md).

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
3. The world update calls 15F580 for each office. The setting "CO cooperate" (world+1450D)
   selects this function, and its default is on.
4. 168170 makes the resource list for a truck: each cargo slot resource that is also in
   world+C338. A truck already has a slot for each resource that its class can carry.
5. 16E290 finds the source in the office slots and tests its stock. It returns null for an
   unknown resource.
6. 1675F0 calculates the score. 169440 sends the truck with the resource pointer. Both are
   generic. 6ECDC0 writes the order code, which is 0 for an unknown resource.
7. The truck loads the resource in the stop order. This code is generic (6BDD00).

Aluminium has the capacity factor 1.0 for open trucks, the same as steel. Thus the truck
can carry it, but steps 2, 4 and 5 stop it. A site that needs aluminium accepts an
office, and then waits. A purchase with money can complete it.

Helicopters use more lists: 106D70, 68C4A0, 68C9D0 and 68C7E0. For a helicopter, 168170 uses
the full central list.

## Limits that a design must obey

- A slot holds one source. If two slots have the same class, the office uses the last one.
- On load, the game makes the slot list again if its length differs from the definition
  (2157F0). It keeps the sources by class. Do not append slots to the list of one office
  (+F78). Append them to the definition (+3D0).
- ResourceGet returns null for an unknown name. `$COST_RESOURCE` stores this null, and the
  progress code (1729BA) reads it without a check. This causes a crash. The same applies
  to a save with a mod resource after the player removes that mod.
- Vanilla resources, for example aluminium, stay valid in a save without the plugin.
- Workers, electricity, heat, vehicles and trains are not cargo. Exclude them.

## Recommended extension

Use a small plugin. Keep the game behaviour for the ten native resources. Add behaviour
only for the others.

Version 0.4.0 does this for each enabled resource. The table uses aluminium as the example:

| Place | Change |
|---|---|
| 16D550 | Add aluminium to the materials that the parked vehicles can carry, if one of them is an open truck. The game uses fixed positions here |
| 16E490 | For an aluminium job, let the game select only from the open trucks |
| 168170, 168900 | Only for vehicles that are not parked in the office. Before the job selection, append aluminium to world+C338 with 54960. Remember the vehicle of the selection. The game makes the list again on each load, so the plugin tests it each time |
| 16E290 | For aluminium, return the source in the aluminium row, if it can hold aluminium (446320, or a cargo station that lists it). An empty row gives no source. If argument 4 is 1, also test the stock (16A490). For a vehicle that is not an open road truck, return null. This excludes helicopters and rail vehicles |
| 16ABD0 | Remove aluminium from the list if an assigned office has an open truck and a source. Without this change, the site refuses workers while it needs aluminium |
| 169440 | If the order code is 0 after the dispatch, write 3 (steel) |

If one hook fails, all hooks only call the game code.

Later: refuse an office that cannot supply the resource (216300, 216AF0, 217530), helicopters,
and correct waste (1AEF90).

Other readers of the list: 1174F0 is only the constructor of the world. 4E09D0 tests if a
resource is in the list, for the user interface. 7481A0 is a window that uses the list count.
Check in the game that this window shows aluminium correctly.

**Phase 1, no new UI and no save data.** Replaced by phase 2 in version 0.3.1. Look for the resource in all sources that the
player already assigned to the office. An open storage with steel and aluminium then
supplies both. The native test 446320 always accepts building type 14 as a source.

**Generic version.** Status: version 0.4.0. The owner reports that deliveries with open,
covered and dump trucks work in the game (2026-12-26).

- The truck type is the first usable class of covered 0, open 1, dumper 2 and concrete 8.
  Waste is allowed only with covered and open trucks.
- The slot class is 1001 for aluminium and 40000000h + a 30-bit hash of the name for all others.
  Saves contain it. Never change the calculation.
- The plugin finds the resources when the game stores its first building definition (21A010).
- 215817: the game keeps the loaded slot list if its length is equal to the definition. If the
  classes differ, the plugin makes the game rebuild the list. The sources stay by class.
- The row name is the text ID of the resource (+40). The building texts are 61D covered, 619
  open, 61A dumper and 61B concrete.
- Order code 3 is correct for all truck types. No reader treats the codes of materials differently.
- A demolition makes no material job (183660), so the hooks do not change the waste removal.
  This is from static analysis.

**Phase 2, a source row for each additional resource.** Status: version 0.3.0 does this for
aluminium. The owner reports that the row works in the game (2026-12-25). Append one slot with a new class to the
definition (+3D0) of each office that has the class "open". Then the game itself draws the
row, and saves, loads, copies and clears the source. No companion file is necessary.

1. 21A010 stores each building definition. Append the slot (class 1001) before it. New offices
   copy their slots from the definition (2ECD0D).
2. 7AF5EF: for the new class, set the text ID of the resource (resource +40) and the type
   text 619 ("Open Storage/Factory").
3. 1F086B, in 1EFAD0: for the new class, test the clicked building for the resource. The game
   has only fixed names. The same code runs for a click without a selected row.
4. 16E290: use only the source in the new slot. If it is empty, there is no source.

The save keeps { building ID, class }. By the code, an old save gets the empty row on load,
and a load without the plugin removes the row and keeps the native sources. Test both.
The class number goes into the save, so it must never change for a resource.

**Truck types.** The project supports only resources for covered, open, dumper and concrete
trucks. The office already uses these truck types. See the scope in
[AGENTS.md](../AGENTS.md#scope).

To give a vanilla building an aluminium cost, change the bill of the definition in memory
(+378) after the load, from a plugin settings file. Do not change the game files.

Modular Building Framework has its own limit of nine names in `[ModuleInstallation]`. That
limit does not come from the game.

## Wear, reconstruction and machine replacement

Status: static analysis on 2026-12-25. The Modular Building Framework notes
(`docs/construction.md`) describe the job control and the office search.

**Reconstruction needs aluminium automatically.** 1C1730 makes the bill from the stages in
the building definition (+378), not from the original bill of the building. It has no
material names. It takes 0.3 of each material and 0.2 of the workdays.

The bill depends on the stage of the material. The function starts at the last stage and
goes back until it has covered the wear:

| Stage | Share of the material in the bill |
|---|---|
| Fully in the worn part | 0.3 |
| Partly in the worn part | 0.3 * worn part of the stage |
| Below the worn part | 0. The function does not reach this stage |

Example: `$COST_RESOURCE aluminium 10` in a building with one stage. At 100% wear, the
reconstruction needs 3 t. At 50% wear, it needs 1.5 t. If aluminium is only in the first of
several stages, a small amount of wear needs no aluminium.

- A change of the definition in memory also applies to buildings that already exist. It
  applies from their next reconstruction.
- If an active reconstruction gets much more wear, 1C12F0 calculates the bill again and adds
  missing materials. Thus aluminium can also appear in an active job.
- The repair uses the same progress limit as a new building (1719A0). Without aluminium, the
  repair stops. This makes the office delivery (phase 1) necessary before phase 3.
- The bill also contains the attached parts of the building that have their own wear.

**Machine replacement does not use `$COST_RESOURCE`.** 1C0A30 uses the bill from
`$COST_ENGINERY` (definition +390), which accepts any resource. No file in `buildings_types`
has this line. If the bill is empty, the game calculates steel, mcomponents and
ecomponents from the building. Do not add only aluminium to an empty +390: this removes the
calculated materials. Add the full bill.

**Waste.** 1AEF90 has a fixed list. Aluminium gives only `waste_other`, not
`waste_aluminium`. This is not an error, but it is not realistic.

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
4. Let the building wear, then start a reconstruction. Check the aluminium in the bill
   against the formula, the delivery and the end of the repair.
5. Save during delivery. Load with the plugin, and then without it.
6. Repeat with only native resources. The behaviour must not change.

## Not known

- The function 15E370, which runs when "CO cooperate" is off. The plugin must do nothing
  in that mode until we know this function.
- Construction by rail, and the machines that build roads and tracks.
