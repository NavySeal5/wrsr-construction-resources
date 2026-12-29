# Add materials to a Workshop building

A construction stage could require 6 t of wood for a roof frame and 1 t of
chemicals for wood treatment. You can specify both quantities in `building.ini`.
Construction Resources 0.5.0 detects both materials at startup.

Use your own Workshop item. The player must also
[install Construction Resources](../../README.md#installation).

## Set the cost of the stage

**An unknown resource name in a building cost can cause a game crash.**
Check the [internal resource name](../for-mod-authors.md) before you edit the cost.
Use only files in your item. Leave the game files unchanged.

Open the building's `building.ini`. Find the `$COST_WORK` line for the applicable
stage. Add these lines with the other costs for that stage.

```text
$COST_RESOURCE wood 6
$COST_RESOURCE chemicals 1
```

The stage keeps its other costs. If the site needs chemicals at a later stage,
put the second line under that stage's `$COST_WORK` line.

## List the building in the Workshop item

Use the folder name of your building in `workshopconfig.ini`.

```text
my_item/
    workshopconfig.ini
    my_building/
        building.ini
        renderconfig.ini
```

For this example, the building entry in `workshopconfig.ini` is as follows.

```text
$OBJECT_BUILDING my_building
```

Restart the game. The plugin reads `my_building/building.ini` automatically.
If several buildings need wood, they share one source row in each office.
Each building can specify a different quantity.

## What the player can do

With the plugin enabled, the office can show both source rows even if the player
keeps `wood = 0` and `chemicals = 0` in `ConstructionResources.ini`.

- For wood, the player can [select an open storage and assign an open truck](wood-delivery.md#set-the-source).
- For chemicals, the player can select a warehouse and assign a covered truck.

[Back to Construction Resources](../../README.md)
