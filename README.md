# Construction Resources

Did you know that we always could simply add any ingame resource to construction costs?
The problem there was simply that the construction offices could not deliver them. This mod can now change this

Construction Resources is a TesmioLoader plugin for *Workers & Resources: Soviet Republic*.
It lets road construction offices deliver any material of type Open, Covered or aggregate.

For example, a mod author can specify wood for a roof frame and chemicals for
wood treatment. The office can send an open truck to collect wood from an open
storage and a covered truck to collect chemicals from a warehouse.

The building sets the materials and quantities for each stage. The plugin leaves
construction costs and deliveries of standard materials unchanged.

## What the office can deliver

Each enabled material has its own source row. The office uses only the source in
that row. You can also select a cargo station connected to a suitable storage
building. The game saves the source assignments with the office.

| Truck | Examples of extra materials | Example source |
|---|---|---|
| Open truck | Wood, aluminium | Open storage |
| Covered truck | Chemicals, fabric, plastics | Warehouse |
| Dump truck | Coal, iron ore, bauxite | Aggregate storage |

The plugin checks the transport class of each resource, including resources from
other mods. It also accepts the concrete mixer class. The base game has no extra
material for mixers. The plugin does not support rail offices, helicopter offices
or materials that require special trucks such as tankers.

## How to use

At startup, Construction Resources reads the construction costs of subscribed Workshop buildings
and local buildings in `workshop_wip`. Each extra material that a suitable truck can carry
gets one source row. The row appears even before you place the building.

The plugin skips the Banana Monument demo by default. To use the demo, set
`ExcludeBananaMonument = 0` in [ConstructionResources.ini](ConstructionResources.ini)
and restart the game. Other buildings and settings can still enable the same materials.

### [Deliver wood from an open storage](docs/examples/wood-delivery.md)

For example, the Waterworks timber dam requires logs. Select an open storage in the
**Wood** row and assign an open truck. Wood and boards have separate rows.
You can leave `wood = 0` in [ConstructionResources.ini](ConstructionResources.ini).

### [Add a material to a Workshop building](docs/examples/workshop-building.md)

**An unknown resource name in a building cost can cause a game crash.**
Check the [resource names and transport rules](docs/for-mod-authors.md) before you add a cost.

To require 6 t of wood, add `$COST_RESOURCE wood 6` to a construction stage in `building.ini`.
List the building in `workshopconfig.ini` as usual. Version 0.5.0 detects wood automatically.

### [Request a material from a DLL](docs/examples/plugin-api.md)

If your DLL adds a cost at run time, request the material in `TsmPluginStart`.
For example, call `api->enable("coal", "my-mod")` if the service is available.
Players can also enable a material manually, for example with `coal = 1`.

## Installation

Use game version **1.2.0.9** (Steam build **26953348**) and
[TesmioLoader](https://github.com/MaxLegend/TesmioLoader) **0.4.6** (API 4).

Vanilla UI Extender is optional. If TesmioLoader cannot install a hook,
Construction Resources stays off and writes the hook name and address to
`tesmioloader.log`. Vanilla UI Extender 1.20 or later can also show the hook
name in **Mod problems** at the main menu.

To disable the plugin and all requests, set `Enabled = 0` in `ConstructionResources.ini`.
Restart the game after you change the settings.

Close the game before an update or removal. To update the plugin, replace only the
DLL and keep your INI file. To remove the plugin, delete its DLL and INI file.

## License

Construction Resources uses the GNU General Public License, version 3 only
([GPL-3.0-only](LICENSE)).
