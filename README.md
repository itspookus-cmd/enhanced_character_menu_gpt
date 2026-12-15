# Enhanced Character Menu

A Destiny-style character screen for Skyrim Special Edition and Anniversary Edition.
When the inventory opens, your character stands dead centre with their whole body in
view, under a header with your name, race, level and XP, and over a footer with your carry
weight and gold. Six equipment boxes sit on each side:

| Left: weapons & combat | Right: armour & wearables |
|---|---|
| Equipped power / shout | Head (helmet, hood, circlet) |
| Right hand | Chest (cuirass, robes, clothing) |
| Left hand | Hands (gauntlets, gloves) |
| Ammo | Feet (boots, shoes) |
| Potions | Amulet (amulet, necklace) |
| Food | Ring |

Your armour rating, health, magicka and stamina sit beside the right column. Hover a box for
everything that fits it; click to equip, right-click to take off, E to equip, F to favourite,
R to hold the item card.

A hotkey switches between this screen and the normal item list. Box size, spacing and
position, plus the camera's zoom, can all be changed in-game.

See [ROADMAP.md](ROADMAP.md) for what's built and what's next.

## Requirements

* Skyrim SE 1.5.97 or AE 1.6.x (AE 1.7 is untested, VR is not supported)
* [SKSE64](https://skse.silverlock.org/)
* [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444)
* [Show Player In Inventory](https://www.nexusmods.com/skyrimspecialedition/mods/178689): shows your character in the menu
* [FLICK](https://www.nexusmods.com/skyrimspecialedition/mods/181603): the camera API and the settings page
* [Magelight UI](https://github.com/Severause/MagelightUI) 1.8.0 or newer: draws the character screen, which is an HTML page
* The Microsoft Visual C++ Redistributable 2015-2022 (x64), which Magelight needs
* Recommended: [Menu Studio](https://www.nexusmods.com/skyrimspecialedition/mods/185362) for a studio background and lighting

Not compatible with [Grid Inventory](https://www.nexusmods.com/skyrimspecialedition/mods/188733),
which replaces the inventory menu entirely.

## The page

The boxes, the hover grid and the item card are one HTML page drawn by Magelight UI over the
inventory: `Data/Magelight/EnhancedCharacterMenu/views/screen/` (`index.html`, `style.css`, `app.js`).
The plugin sends it what's equipped and carries out what it asks. Open `index.html` in a browser to see
it with made-up gear (`demo.js`, not shipped).

Tiles follow the owner's Destiny-style frame design: a thin white edge, a dark ring inside it, and the
item's **rarity colour** behind its transparent picture. A star in the upper left means enchanted; a
Roman numeral in the lower right is the smithing quality (Fine I ... Legendary VI). Hovering a tile
shows its card: name, rarity and quality in words, type, damage or armour as the inventory shows them
(with the change against what's equipped: ▲ better, ▼ worse), weight, value, effects, description.

## Rarity

From the owner's guide, `docs/Skyrim-Rarity-Guide.txt`. Six rarities: **Common** (grey), **Uncommon**
(green), **Rare** (blue), **Epic** (purple), **Legendary** (orange), **Mythic** (gold), plus
**Unclassified** (slate) for gear no rule places. For an item, the first that applies:

1. **Hand-picked** through `Data/Magelight/EnhancedCharacterMenu/rarity.csv` (the
   artifacts as Mythic, Chillrend as Legendary). A custom name never changes rarity.
2. **Daedric artifacts**: Mythic.
3. **Material**, most specific first: steel plate Rare; daedric, dragonplate, dragonscale, dragonbone
   Legendary; glass, ebony Epic; silver, dwarven, elven, orcish (and scaled, falmer) Rare; imperial,
   steel, leather, Ancient Nord Uncommon; iron, hide, fur, studded (and wood, forsworn) Common.
4. **Named fallbacks** marked with `?` in `rarity.csv` apply only after material matching.
5. Otherwise **Unclassified**.

Spells and shouts keep their own scale. Enchantment never raises rarity. Grids put worn
items first, then sort by rarity (highest first), improvement and name.

For translated games, `forms.csv` maps the originating plugin and local form ID to a
catalogue name for all 16 named exceptions. Unmapped items still use material keywords
and names. Exact icon files take precedence. Reload both CSV files and the icon cache
through **F7 → Enhanced Character Menu → Item pictures → Look for new pictures**.

## Item pictures: the icon pack

Pictures come from `Data/Magelight/EnhancedCharacterMenu/icons/`. The mod ships the owner's
*Northglass* pack: 659 base-game weapons, armour, clothing and jewellery (434 pictures, transparent,
256 px). Its weapons from the earlier *Skyrim Weapon Icons* pack had their flat tier backgrounds
taken out so the rarity colour shows behind them (`tools/northglass.py`). An item gets the picture
its name has in `icons/Northglass/index.csv`, or a file named after it (`Daedric_Sword.png`, in any
folder), or `icons/<plugin>/<form ID>.png`, or `icons/types/<type>.png`. Items without one show their
name. See `icons/README.txt`; in game, *Item pictures > Write the icon list* writes `icon-list.csv`:
every item, its rarity and the picture it gets.

## Using it

* Open the inventory. The character screen shows by default.
* **G** switches between the character screen and the item list (rebindable).
* Hover a box for everything else that fits it; click one to equip it, right-click to take it off.
* **Ammo** manages arrows and bolts. **Potions** and **Food** open consumable lists.
  Click a stack or press **E** to use one. Poisons stay in Skyrim's inventory.
* If the page fails to render or acquire input within five seconds, use the original
  inventory. Press **G** to retry. Always install the matching DLL and page together.
* **Mouse wheel** zooms the camera in and out (over the grid it scrolls).
* **Tab** or **Esc** closes the inventory.
* Settings are in FLICK's menu (F7 by default) under *Enhanced Character Menu*.

## Building

Requirements: Visual Studio 2022 (Desktop development with C++), CMake 3.21+,
[vcpkg](https://github.com/microsoft/vcpkg) with `VCPKG_ROOT` set.

```
git clone --recurse-submodules https://github.com/itspookus-cmd/enhanced_character_menu_gpt.git
cd enhanced_character_menu_gpt
cmake --preset vs2022
cmake --build --preset vs2022
```

When enabled, the Windows build workflow packages `SKSE/Plugins/` (the DLL)
and `Magelight/EnhancedCharacterMenu/` (the page), ready to install with a mod manager.

Set `-DMOD_ROOT=<your MO2 mod folder>` to copy the DLL and matching page on local builds.

## Checks

Run these commands from the repository root in a Visual Studio developer prompt
with Python 3 and Node 18+ installed. These tools are for development only.

```
python tests/catalog.py
node tests/menu.cjs
if not exist build mkdir build
cl /std:c++20 /EHsc tests/policy.cpp /Fo:build/policy.obj /Fe:build/policy.exe
build\policy.exe
```

The tests cover catalogue integrity, simulated page input and portable native logic.
In Skyrim, verify the camera, toggling G, changing ammo, consuming a single item,
and selecting two differently improved copies of the same base item. Check that a
missing page leaves the inventory usable. See [the test checklist](docs/QA.md).

## Credits

* **ItzIvy05**: [Show Player In Inventory](https://github.com/ItzIvy05/Show-Player-In-Inventory).
  This mod builds on its camera, and the build setup follows its layout.
* **Fuzzles**: [FLICK](https://github.com/Fuzzlesz/FUCK_API), the camera API and settings UI.
* **Severause**: [Magelight UI](https://github.com/Severause/MagelightUI) (MIT), which draws the page. Its API
  headers are in `src/Magelight/` with their licence.
* **Northglass** icon pack and the rarity guide and frame design: the project owner. The weapon art
  carried over from *Skyrim Weapon Icons* credits the Elder Scrolls Wiki; check its permissions
  before a public release.
* **maartenharms**: [Menu Studio](https://github.com/maartenharms/menu-studio), the studio background.
* **skypia0147**: [Grid Inventory](https://github.com/skypia0147-dev/grid-inventory), whose item
  type names the icon pack's fallbacks use.
* **alandtse** and the CommonLibSSE-NG contributors: [CommonLibVR (ng)](https://github.com/alandtse/CommonLibVR).
* The SKSE team.

Permission to build on these mods was given by their authors.

## License

[GPL-3.0](LICENSE), with the modding and linking exceptions in [EXCEPTIONS.txt](EXCEPTIONS.txt).
