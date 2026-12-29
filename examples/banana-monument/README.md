# Banana Monument

The monument is 20.33 m high, including the base. Its government loyalty strength
is 5% and its radius is 250 m.

## Use the local item

1. [Install Construction Resources](../../README.md#installation). Close the game.
2. Copy the [3865869776](3865869776/) folder to `media_soviet\workshop_wip\`
   in the game folder. Keep the numbered folder and its contents together.
3. In the `[ConstructionResources]` section of `ConstructionResources.ini`, set
   `ExcludeBananaMonument = 0`. Add the line if it is missing.
4. Start the game with TesmioLoader.
5. Place **Banana Monument** and connect a footpath to one of the four sides.
6. Assign a road construction office. Set one source for each material.

| Construction stage | Material | Internal name | Quantity | Truck |
|---|---|---|---|---|
| Base | Raw coal | `rawcoal` | 5 t | Dump |
| Base | Bauxite | `bauxite` | 5 t | Dump |
| Statue | Crops | `plants` | 5 t | Covered |
| Statue | Alcohol | `alcohol` | 5 t | Covered |
| Statue | Food | `food` | 5 t | Covered |
| Statue | Aluminium | `aluminium` | 5 t | Open |

The base needs 30 workdays. The statue needs 70 workdays. To change the quantities,
edit [building.ini](3865869776/BananaMonument/building.ini) before you start construction.

Construction Resources 0.5.0 skips this demo by default. With the exclusion off,
the plugin reads all six materials from `building.ini`. Each material appears once in the office.

To remove the item, close the game and remove its numbered folder. Keep the item
if a save still uses the monument.

## Rebuild the model

The item contains the complete game files. To change the geometry or textures,
edit `make_model.py`. Use Python with NumPy and Pillow 13, and Blender 5.2.
Run these commands from this directory.

```powershell
python make_model.py
blender --background --factory-startup --python render.py -- --icon
blender --background --factory-startup --python render.py
```

The first command writes the two models, textures and collision data. The second
renders the menu icon. The last renders the model to `build\banana\banana-monument.png`
in the repository. You can add `-- --detail` or `-- --distant --shadow` to the last
command to check the base or the distant model.
