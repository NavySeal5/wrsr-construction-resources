# For mod authors

Construction Resources lets the construction offices deliver more resources. All of them are off
by default. Your mod can turn on the resources that its buildings need. The player does not have
to change a setting: a request wins over a 0 in `ConstructionResources.ini`. Only `Enabled = 0`
turns everything off.

## Without a DLL

Put a file `construction_resources.txt` in the main folder of your Workshop item, beside
`workshopconfig.ini`. Write one internal resource name in each line:

```
; Resources for the buildings of this mod
wood
chemicals
```

The file counts for each subscribed item, also if the player does not use the item in a save.

## With a TesmioLoader plugin

Include `include/construction_resources_api.h` and call `enable("wood", "my-mod")` in
`TsmPluginStart`. The header has an example. The service is null if this plugin is not installed.

## Which resources are possible

- Use the internal name of the game, for example `plants` for crops, `yellowcake` for uranium
  oxide and `eletronics` for electronics. The settings file has the list.
- Resources of other mods are also possible. This is not tested in the game yet.
- The resource must go in covered, open, dump or concrete trucks. Liquids, cement, meat,
  livestock and nuclear fuel are refused. Waste is refused, but plastic waste is possible.
- The loader log shows each refused name and the reason.

A request only lets the offices deliver the resource. Your building needs the cost itself, for
example `$COST_RESOURCE wood 10`. A cost with an unknown resource name can crash the game.
