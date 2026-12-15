# Roadmap

The current screen uses Magelight with six slots per side. See [README](README.md)
for current controls and [QA](docs/QA.md) for verification. Earlier iterations below are historical.

Built in iterations. Each one has to work in-game before the next starts.

## Iteration 1: the screen and the camera (done, merged)

- [x] When the inventory opens, the character is framed **dead centre** with the **whole body** in view
- [ ] **Zoom**: mouse wheel and a settings slider change how much of the screen the character fills
- [x] Ten boxes: power, right hand, left hand, ring 1, ring 2 on the left; head, body, hands, feet, neck on the right
- [x] Each box shows the name of what's equipped in that slot (placeholder until item images arrive)
- [x] The item list is hidden while the character screen shows; a hotkey (G) switches back and forth
- [ ] Settings panel in FLICK: box size, spacing, column positions, opacity, camera zoom and offsets
- [ ] Layout edit mode: drag each box where you want it
- [ ] Closing the inventory puts everything back as it was

**Done when** all of the above works in-game with Show Player In Inventory, and the log
explains anything that goes wrong.

Unchecked items above were not tested in-game yet.

## Iteration 2: hover grids and equipping (done, merged)

- [x] Hovering a box opens a grid on the column's outer side, as in Destiny, of everything that can go in that slot:
      armour by slot, weapons/shields/torches/spells by hand, powers and shouts, rings
- [x] Tempered, enchanted and renamed copies show separately; stacks show a count
- [x] Click to equip, right-click to take off (in the grid, or on the box itself), through the game's own equip system
- [x] The grid stays open while the cursor moves into it, scrolls with the mouse wheel past a set number of rows
- [x] Count squares beside each box: one lit square per other item for that slot (up to 9)
- [x] Settings: grid columns, rows, cell size, count squares on/off

## Iteration 3: item images (replaced by iteration 4)

- [x] ~~FLICK renders, Grid Inventory's icons, posed renders, Grid Inventory's ink tiles~~: none looked
      right in game, see FINDINGS

## Iteration 4: the character screen as an HTML page in Magelight UI (in progress)

- [ ] The page opens over the inventory with the character screen and gets the mouse; Esc and Tab close
- [ ] Destiny-dark tiles in the tier's colour, both columns, slot names and "+N" counts
- [ ] Hover grid on the outer side; click to equip, right-click to take off; the wheel scrolls it
- [ ] Destiny card on hover: name, tier and type, stats with bars, enchantment effects, description
- [ ] Mouse wheel zooms the camera outside the grid; G still switches to the item list and back
- [ ] Icon pack: icons/<plugin>/<form ID>.png, icons/types/<type>.png; "Write the icon list" in the settings
- [ ] The owner's icon pack (Skyrim Weapon Icons): found by item name, tier from its folder, its six tier colours

## Iteration 5: the owner's mockup (in progress)

- [x] Header: emblem, name, race and level, XP bar; tabs; settings (first in-game look liked)
- [ ] Header kept clear of Menu Studio's buttons in the top-right corner
- [ ] Left: power, right hand, left hand, three spare boxes (empty, no function yet). Right: head, chest, hands, feet, amulet, ring
- [ ] The gold corners stay on the box last hovered
- [ ] Empty boxes show their slot's glyph: horned helm, cuirass, gauntlet, boot, amulet, ring
- [ ] Armour rating and health / magicka / stamina beside the right column; DRAGONBORN banner under the character
- [ ] Footer: carry weight, gold; E equips, F favourites, R holds the card, Esc closes
- [ ] The menu's own bottom bar hides under the footer, and comes back with the item list
- [ ] Rarity per the owner's guide (exceptions, material, pack tier, Unclassified); quality numerals I-VI; enchanted star
- [ ] The owner's frame design on every tile; Northglass pictures for the base game's equipment
- [ ] Card: rarity and quality in words, damage or armour as the inventory shows it, change against the equipped item

## Later

- Menu Studio integration: a button on its action strip, and hiding the item preview through its API
- Other menus Show Player In Inventory supports (barter, containers)
- Transparent PNG export of the character

## Decisions so far

- **Background**: Menu Studio, not our own. It already does a studio void and lighting.
- **UI**: FLICK (ImGui), the same framework Show Player In Inventory and Menu Studio use, not an HTML framework.
- **Where it lives**: inside the inventory menu, as Show Player In Inventory only frames the
  character in vanilla menus. The item list is hidden while our screen shows.
- **Camera**: Show Player In Inventory's FLICK camera session is resumable, so ours pauses it
  while the character screen shows and hands it back on close.
- **Ring 2**: greyed out in vanilla, as the game allows one ring. Dropped in iteration 5 for the mockup's layout (one ring).
- **Left column's last three boxes**: spare, empty and inert, use to be decided (they were bow, ammo and dagger for a day).
- **Grid Inventory**: not supported, as it replaces the inventory menu.
- **Runtimes**: SE 1.5.97 and AE 1.6.x in one DLL. AE 1.7 once tested. No VR.
