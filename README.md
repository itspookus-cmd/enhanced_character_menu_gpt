# Enhanced Character Menu

A Destiny-style character screen for Skyrim Special Edition and Anniversary Edition.
When the inventory opens, your character stands dead centre with their whole body in
view, under a header with your name, race, level and XP, and over a footer with your carry
weight and gold. Six equipment boxes sit on each side:

| Left: weapons & combat | Right: armour & wearables |
|---|---|
| Equipped power / shout (the diamond) | Head (helmet, hood, circlet) |
| Right hand | Chest (cuirass, robes, clothing) |
| Bow: your last bow or crossbow, click to take it in hand | Hands (gauntlets, gloves) |
| Ammo: arrows or bolts | Feet (boots, shoes) |
| Dagger: your last dagger, click to take it in hand | Amulet (amulet, necklace) |
| Left hand | Ring |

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

Tiles are Destiny's: the item's picture on its tier's colour. Six tiers, as in the icon pack:
**Mythic** (yellow), **Legendary** (purple), **Epic** (blue), **Rare** and **Uncommon** (green),
**Common** (grey). An item takes the tier of the folder its picture is in; anything else is tiered by
material: Daedric artifacts, shouts and master spells Mythic; daedric and dragon Legendary; ebony and
stalhrim Epic; glass, Nordic, Blades, honed, Dawnguard and crossbows Rare; orcish, dwarven, elven,
falmer, silver and the like Uncommon; the rest Common. Hovering a tile shows its card: name, tier and
type, damage or armour, weight, value, its enchantment's effects and its description.

## Item pictures: the icon pack

Pictures come from `Data/Magelight/EnhancedCharacterMenu/icons/`. An item gets the picture named
after it (`Daedric_Sword.png`, in any folder), or `icons/<plugin>/<form ID>.png`, or
`icons/types/<type>.png`. Items without one show their name. The mod ships the owner's
*Skyrim Weapon Icons* (250 weapons). See `icons/README.txt`; in game, *Item pictures > Write the icon
list* writes `icon-list.csv`: every item, its tier and the picture it gets.

## Using it

* Open the inventory. The character screen shows by default.
* **G** switches between the character screen and the item list (rebindable).
* Hover a box for everything else that fits it; click one to equip it, right-click to take it off.
* **Mouse wheel** zooms the camera in and out (over the grid it scrolls).
* **Tab** or **Esc** closes the inventory.
* Settings are in FLICK's menu (F7 by default) under *Enhanced Character Menu*.

## Building

Requirements: Visual Studio 2022 (Desktop development with C++), CMake 3.21+,
[vcpkg](https://github.com/microsoft/vcpkg) with `VCPKG_ROOT` set.

```
git clone --recurse-submodules https://github.com/itspookus-cmd/enhanced_character_menu.git
cd enhanced_character_menu
cmake --preset vs2022
cmake --build --preset vs2022
```

Every push is also built on GitHub Actions; each run's artifact holds `SKSE/Plugins/` (the DLL)
and `Magelight/EnhancedCharacterMenu/` (the page), ready to install with a mod manager.

Set `-DMOD_ROOT=<your MO2 mod folder>` to have each build copied there.

## Credits

* **ItzIvy05**: [Show Player In Inventory](https://github.com/ItzIvy05/Show-Player-In-Inventory).
  This mod builds on its camera, and the build setup follows its layout.
* **Fuzzles**: [FLICK](https://github.com/Fuzzlesz/FUCK_API), the camera API and settings UI.
* **Severause**: [Magelight UI](https://github.com/Severause/MagelightUI) (MIT), which draws the page. Its API
  headers are in `src/Magelight/` with their licence.
* **maartenharms**: [Menu Studio](https://github.com/maartenharms/menu-studio), the studio background.
* **skypia0147**: [Grid Inventory](https://github.com/skypia0147-dev/grid-inventory), whose item
  type names the icon pack's fallbacks use.
* **alandtse** and the CommonLibSSE-NG contributors: [CommonLibVR (ng)](https://github.com/alandtse/CommonLibVR).
* The SKSE team.

Permission to build on these mods was given by their authors.

## License

[GPL-3.0](LICENSE), with the modding and linking exceptions in [EXCEPTIONS.txt](EXCEPTIONS.txt).
