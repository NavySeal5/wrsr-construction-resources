# Construction Resources

This plugin lets road construction offices in *Workers & Resources: Soviet Republic*
deliver more materials. Open trucks can carry wood, covered trucks can carry
chemicals, and dump trucks can carry coal. Each extra resource gets a source row
in the office window. Construction costs stay the same.

## Installation

Use game version **1.2.0.9** (Steam build **26953348**). Install
[TesmioLoader](https://github.com/MaxLegend/TesmioLoader) **0.4.6** (API 4).
If you subscribe to a Workshop building that needs this plugin, install the plugin separately.

1. If you build from source, install Visual Studio 2022 with the C++ tools.
   In PowerShell, run `.\build.ps1 -SdkDirectory '..\TesmioLoader\src'` from the
   repository root. Use the path to the folder that contains `tesmio_api.h`.
2. Close the game. Copy `build\ConstructionResources.dll` and
   [ConstructionResources.ini](ConstructionResources.ini) to
   `tesmioloader\plugins\` in the game folder.
3. Start Steam, then run `tesmioloader\tesmiolauncher.exe`. Enable **CO cooperate**.
   Assign a suitable truck to the office. Select a source for each extra resource
   in the office window.

All extra resources are off by default. Mods can request them automatically.
To enable wood yourself, set `wood = 1` in the INI file and restart the game.

Close the game before you update or remove the plugin. To update it, replace
only the DLL. To remove it, delete the DLL and its INI file.

## For mod authors

To require 10 t of wood, add `$COST_RESOURCE wood 10` to a construction stage in
[building.ini](test-mod/9100000050/cr_wood_storage/building.ini).
An unknown resource name in a building cost can cause a game crash.

Request delivery in one of two ways.

- **Workshop item** — Put `construction_resources.txt` beside `workshopconfig.ini`.
  Write `wood` on its own line. Use one internal resource name per line.
- **TesmioLoader plugin** — Call `api->enable("wood", "my-mod")` in
  `TsmPluginStart`. See the [API example](include/construction_resources_api.h).

See the [mod author guide](docs/for-mod-authors.md) for supported resources and settings.
