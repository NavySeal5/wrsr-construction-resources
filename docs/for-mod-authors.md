# For mod authors

## Automatic detection in version 0.5.0

List your building with `$OBJECT_BUILDING` in `workshopconfig.ini`. Put the cost
in the applicable stage of its `building.ini`, for example `$COST_RESOURCE wood 6`.
The plugin detects wood automatically. You can leave `wood = 0`
in [ConstructionResources.ini](../ConstructionResources.ini).
See [Add materials to a Workshop building](examples/workshop-building.md).

At startup, the plugin reads subscribed items in `steamapps/workshop/content/784150`
and local items in `media_soviet/workshop_wip`. If you set `workshop_path` in
TesmioLoader, the plugin uses that path for subscriptions. It reads only the buildings
that each item lists. Keep each INI file at or below 1 MiB.
Use one `$COST_RESOURCE` line per material with a positive quantity. The plugin ignores
standard materials, `$COST_RESOURCE_AUTO`, machine replacement costs and production inputs.
Restart the game after a change.

The office shows each material once, even if the republic has no buildings from the item.
The plugin supports up to 64 extra materials. Settings and DLL requests have priority
over automatic detection. Set `Enabled = 0` to disable the plugin.

### Banana Monument

The default setting `ExcludeBananaMonument = 1` skips the [demo](../examples/banana-monument/README.md).
Set it to `0` and restart the game to test the demo.
Other buildings, settings and plugins can still enable any of its six materials.

## With a TesmioLoader plugin

If your DLL adds a cost at run time, request the material before the game loads the first building.
Include [construction_resources_api.h](../include/construction_resources_api.h).
Get the service in `TsmPluginStart`. If Construction Resources is missing or off,
the service pointer is null. Check the pointer before you call `enable`.
See [Request coal from a TesmioLoader plugin](examples/plugin-api.md).

If your building already lists the cost, you can check `api->isEnabled("wood")`
after the game loads the building definitions. For example, Waterworks checks wood
when the player places a timber dam. It also offers a recipe that uses only planks for the frames.

## Which resources are possible

- Use 1 to 31 ASCII letters, digits, underscores, hyphens or periods. Copy the
  internal name exactly. For example, use `plants` for crops, `yellowcake` for
  uranium oxide and `eletronics` for electronics.
- Omit standard construction materials such as steel and boards. Road offices
  already deliver them.
- The plugin checks covered trucks first, then open trucks, dump trucks and
  concrete mixers. It uses the first suitable type. It ignores secondary classes.
- Oil, cement, meat, livestock and nuclear fuel require other trucks. For waste,
  only open or covered trucks qualify. For example, `waste_plastic` uses an open truck.

## Resources from another mod

The other mod must supply the resource before the game loads the first building
definition. Use its internal name in the building cost. To test
delivery through settings, put the names in `ExtraResources`, separated by commas.
Restart the game. Check `tesmioloader.log` for `enabled resources:` or a refusal
such as `unknown resource` or `no suitable truck`.

**An unknown resource name in a building cost can cause a game crash.**
Keep the mod that supplies the resource installed while a save needs it.
The [in-game tests](../STATUS.md) do not yet cover resources from other mods.
