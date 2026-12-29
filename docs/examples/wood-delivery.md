# Deliver wood from an open storage

Suppose a construction stage requires 6 t of wood for a roof frame. A road
construction office can send an open truck to collect the wood. The office can
get boards from a different source.

## Enable wood

[Install Construction Resources](../../README.md#installation). Start the game
with TesmioLoader. If a Workshop building lists wood in its construction costs,
the office gets a **Wood** row automatically.

To enable wood manually, set `wood = 1` in `ConstructionResources.ini` beside
`ConstructionResources.dll`. Restart the game.

## Set the source

1. Put wood in an open storage with a road connection.
2. Assign an open truck to a road construction office.
3. Open the office window. Select the **Wood** row, then select the open storage
   on the map. You can also select a cargo station connected to that storage.
4. Assign the office to the site. Supply the workers and other materials that
   the site needs.

When the site needs wood, check the truck's route. The truck must collect wood
from the selected source. Check the quantity of wood at the site after the truck
unloads. A small truck can make more than one trip.

## If the truck does not leave

| What you see | What to check |
|---|---|
| The office has no wood row. | Look for `wood` in the `enabled resources:` line in `tesmioloader.log`. Check `Enabled = 1` and restart the game after a change. |
| The wood row is empty, but the boards row has a source. | Select a source in the wood row. The office uses the boards row only for boards. |
| The selected source has no wood. | Supply wood to that source or select another source in the wood row. The office does not search the other rows. |
| The site lists no wood. | Check the current construction stage. The setting lets the office deliver wood. It does not add wood to the building cost. |

[Back to Construction Resources](../../README.md)
