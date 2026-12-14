# Findings log

Measured facts and things tried, so nobody has to rediscover them. Newest first.
Each entry: what was tried or observed, what happened, and what we decided.
Mark anything not yet confirmed in-game as **unverified**.

---

## 2026-12-15: The owner's mockup as the character screen (unverified)

The owner sent the look they want: a dark Nordic header (emblem, name, race and level, XP bar,
Map / Skills / Character / Inventory / Magic / Journal tabs, settings), the character centre, square
tiles with the slot names outside them, armour and health / magicka / stamina beside the right column,
a DRAGONBORN banner under the character, and a footer with carry weight, gold and E / F / R / Esc keys.

- Built on the Magelight page, not FLICK or Scaleform: serif names, letter spacing, glows and gradients
  are CSS. Checked in a browser against `demo.js` at 1672x941 (the mockup's size), 1024x768 and 2560x1080.
- Slots are now six a side: power (a diamond above the left column), right hand, bow, ammo, dagger,
  left hand | head, chest, hands, feet, amulet, ring. Ring 2 is gone (vanilla allows one ring).
- Skyrim has no bow or dagger slot. Decided: they're quick-swap boxes. Each shows the bow (or dagger)
  in hand, else the last one used, kept in the SKSE co-save (record `QSWP` under `ECMN`). Clicking the
  box or pressing E takes it in hand: a bow in both hands, a dagger in the right.
- The hover grid now fits its columns to the room between the box and the screen's edge: with the
  mockup's spacing, a four-column grid covered the left column (seen in the browser). Grid cells
  default to 0.72 of a box. Settings version 2 resets old box positions and the cell size once.
- On a narrow screen (4:3, 5:4) the columns move in so the slot names still fit.
- Armour rating is `Actor::CalcArmorRating()`. Unverified that it matches the game's own number:
  the log line `armour rating shown X (damage resist Y)` on each open is there to compare.
- Tabs: Map, Skills, Magic and Journal close the inventory and open that menu through the UI message
  queue; Inventory switches to the item list; the gear switches to the item list and opens FLICK.
  Unverified that every menu opens cleanly this way.
- F toggles the game's favourite mark (items: `InventoryChanges::SetFavorite`, spells and shouts:
  `MagicFavorites`). Unverified for a plain stack with no extra data (it's passed no extra list).
- The menu's own bottom bar (`_root.Menu_mc.bottomBar`, vanilla `BottomBar_mc`) is hidden under the
  page's footer while the character screen shows, and shown again on switching back.

## 2026-12-12: The owner's icon pack (Skyrim Weapon Icons); tiers follow it (unverified)

- The pack: 250 weapons, 300x300 RGB PNGs with the tier colour as background, in folders "1 Mythic" ...
  "6 Common", named after the weapon (Daedric_Sword.png), with weapon_tiers.csv. Every file name matches its
  weapon's name letter for letter (letters and digits only, lower case), no duplicates. Pictures are from the
  Elder Scrolls Wiki (its README).
- Decided: look pictures up by the item's name as well as by form ID, in any folder; a folder named for a tier
  gives the item that tier (box, picture and card agree). Tiers are now the pack's six (Common, Uncommon, Rare,
  Epic, Legendary, Mythic) and colours; the keyword rules follow the pack's material rules; enchantment no
  longer raises the tier. Pictures fill the whole tile (their background is the tier colour).
- Checked in headless Chrome with the pack's pictures. Unverified in game.

---

## 2026-12-12: The character screen moves to an HTML page in Magelight UI (unverified)

- Owner: the FLICK-drawn tiles and pictures didn't work well; wants the UI in HTML with Magelight UI, a
  Destiny-dark look, and pictures from an icon pack the owner makes.
- Read Magelight 1.11.0 (docs/CPP.md, api/MagelightUI_API.h): a DLL registers a mod, makes a fullscreen
  Panel view, InteropCall(view, channel, text) reaches the page's magelight.on(channel), and the page's
  magelight.send reaches RegisterJSListenerEx callbacks on the page thread (post to the game with
  PostGameTask, never SKSE AddTask). UI mode gives the page the cursor and keys; its source keeps the
  Inventory's cursor under its carrier menu, and a 0.31 note says pages open over the Inventory.
  kUIModeFlagPassPolledKeys (1.8.0) lets other plugins' GetAsyncKeyState see keys, for FLICK and our toggle.
- Built: Page.cpp (view, UI mode on show, state JSON on change, commands equip/unequip/card/zoom/close/frame),
  IconPack.cpp (icons/<plugin>/<local form ID>.png, then icons/types/<category>.png; icon-list.csv writer).
  Escape leaving UI mode closes the inventory; Tab asks the plugin to close it.
- Risk: the InventoryMenu's AdvanceMovie may stop while another menu holds input (Menu Studio's note about
  FLICK). The page sends "frame" every animation frame and the plugin runs one shared Update() from either.
- Removed: everything FLICK drew (boxes, grid, card, Grid Inventory skin and angles, FLICK renders).
- Checked: the page in headless Chrome with demo data (layout, grid flyout, card, name fitting).
- Unverified: all of it in game.

---

## 2026-12-12: Grid Inventory's angles and ink skin (unverified)

- Owner: the Destiny-style posed renders didn't look good; wants Grid Inventory's equipment tiles (its EQUIP
  panel, ink skin), split into our two columns.
- Read Grid Inventory's capture (ItemPreview.cpp, IconCache.cpp): it draws the vanilla Inventory3DManager scene
  into the backbuffer during its own menu's PostDisplay, twice (over black, then white) for alpha, copies the
  patch out and restores the backbuffer. Not ported: it needs the Inventory3DManager scene, which FLICK's
  SetItemDisplayHidden (asked by us and by Show Player In Inventory) keeps empty in the inventory.
- Its pictures' good angles are data: GridInventory_items.ini (4900 lines, "Plugin|0xLocalID[|F|M] = rx, ry,
  rz, scale") and _categories.ini, applied as SetEulerAnglesXYZ on the preview model's local rotation. The
  preview's camera looks from +Y (screen right -X, up +Z), as FLICK's RenderModel does at yaw 0 / pitch 0, so
  the same Euler angles go on our clone; zoom = FLICK margin 1.03 / scale. Copies ship in Angles/; a player's
  own GridInventory_*.ini are read after and win.
- Skin: paper_parchment.png, wash_*.png, slot_*_ink.fic (converted to PNG) in Skin/. Tier shown as a corner
  triangle (Grid Inventory marks rarity the same way).
- Removed: the principal-axes posing.
- Unverified: that the angles match Grid Inventory's pictures under FLICK's camera; FLICK's studio light
  against the game's inventory light.

---

## 2026-12-12: Grid Inventory icons dropped; Destiny-style tiles with our own posed renders (unverified)

- Saw (owner): the icon pack didn't render, and the owner didn't like Grid Inventory's icons anyway.
  Reference instead: Destiny 2 item tiles (mobalytics.gg/destiny-2/weapons): weapon on the diagonal,
  tile coloured by tier, hover card with name, tier/type and description.
- Decided: back to FLICK's RenderModel, posed by the mesh's own principal axes instead of BSInvMarker.
  Vertices come from BSGraphics::TriShape::rawVertexData (half floats unless VF_FULLPREC), through each
  shape's world transform. Long axis to the screen diagonal (weapons, bows, torches) or up (armour); thin
  axis to the camera. Grip end = the end nearer the mesh origin. FLICK's camera at yaw/pitch 0 looks from
  +Y: screen right -X, up +Z. Per-kind tilt/turn/roll sliders on top, saved in [Pictures].
- Tiers from material keyword editor IDs; enchanted +1. Destiny's colours: Exotic CEAE33, Legendary 522F65,
  Rare 5076A3, Uncommon 366F42, Common C3BCB4.
- Removed: GridIcons (pak reader, icon pack export).
- Unverified: everything above in-game; whether rawVertexData is kept for loaded ground meshes; which way
  armour faces after posing; why helmet/gauntlets/boots failed in the first FLICK attempt (the log now
  says how many shapes and vertices each mesh gave).

---

## 2026-12-12: Grid Inventory's pak not found on the owner's setup (verified); added a shipped icon pack

- Saw (log): `[GridIcons] Data/SKSE/Plugins/GridInventory_icons.pak: 0 pictures, 0 items (not found)`.
  Grid Inventory's icons only exist after it has been run with Precache All; nothing ships with it for us.
- Decided (owner): players shouldn't need Grid Inventory. Added "Make icon pack": base game/DLC/CC weapons,
  armour, torches and spells (same rule as Grid Inventory's ShippableSource), sex-specific armour left out,
  shrunk to 128 px PNGs in SKSE/Plugins/EnhancedCharacterMenu/IconPack. Lookup: the player's own pak first,
  then the pack. A raw pak is ~250 KB per picture, too big to ship as is.
- Unverified: the export in-game, pack size, picture quality at 128 px.

---

## 2026-12-12: FLICK-rendered item pictures look wrong (verified); switching to Grid Inventory's icons

- Saw (screenshot): Iron War Axe tiny and end-on; Iron Armor cuirass a thin edge-on sliver; helmet,
  gauntlets and boots had no picture. Iron HelmetGND and BootsGND carry no BSInvMarker.
- So applying the BSInvMarker angles with `NiMatrix3::SetEulerAnglesXYZ` before FLICK's camera does
  not reproduce the game's preview angle. Not investigated further.
- Decided (owner): read Grid Inventory's icon file instead. Its icons come from the game's own
  Inventory3DManager preview. Pak format and key from its IconCache.cpp: records are
  `magic | key u64 | w | h | fmt | [36B rot for FIC6/7/9] | len | RGBA`; key = ModelSlot32 << 32 | angle/light
  hash. We index by the top 32 bits only (mesh slot) and take the last record per slot, so its
  per-item angle settings don't need reproducing. BGRA (DXGI 87/88) is swapped; 10-bit records skipped.
- Unverified: that our ported ModelSlot32 gives the same slots in-game, and that FLICK loads the PNGs.

---

## 2026-12-12: Freeze on opening the inventory with item pictures (verified, fixed)

- Saw: the game froze the moment the inventory opened. The log showed five meshes loaded within
  2 ms, though the loader takes two per call, then nothing.
- Cause: SKSE runs its task queue until it's empty, including tasks added while it runs. The
  picture loader queued itself again from inside its own task to run "next frame", so it ran
  forever within one frame and the main thread never got out. The post-equip rescan did the same
  three times over (finite, so no freeze, but it never spread over frames as meant).
- Fix: no task ever queues itself. The first box's `Draw()` (render thread, once per drawn frame)
  asks for one main-thread `FrameTick()` through `AddTask`, guarded by a flag cleared at the end
  of the task. Pictures and post-equip rescans run from there.
- Rule (CLAUDE.md): never call `AddTask` from inside a task to get a later frame.

---

## 2026-12-11: Hover grid tested in-game (verified)

The owner ticked every item on PR #2's checklist: the grid opens on the outer side and stays
open moving into it; click equips, right-click unequips (grid and box); one-handers, shields,
torches and spells in each hand; two-handers from the right-hand grid; powers and shouts swap;
the item list (G) shows the new equipment; long grids scroll; count squares are right.
So equipping through SKSE's task queue works while a FLICK window holds the mouse.

## 2026-12-11: Item pictures, approach (unverified)

- `BSModelDB::Demand` adds `meshes\` itself and returns the model cache's shared template, so
  it must be cloned before changing anything (Menu Studio's Backdrop.cpp, same finding).
- Each item's ground mesh carries the game's inventory preview angle as a `BSInvMarker` extra
  data named "INV" (Euler XYZ, fixed-range). Applied to the clone's rotation before rendering.
- FLICK's `RenderModel` (API v9+) photographs a loaded model to a PNG on its writer thread;
  `transparent` clears the backdrop. Shapes with no loaded texture are skipped, so the render
  waits 8 frames after the load.
- Pictures are driven by a self-rescheduling SKSE task, not AdvanceMovie, which stops while a
  FLICK window holds the mouse (the grid would never get its pictures).

---

## 2026-12-11: First in-game test of iteration 1 (verified)

Setup: AE, SkyUI, Show Player In Inventory + FLICK, no Menu Studio, no Skyrim Souls RE.
Screen 2576x1078 (21:9). Default settings.

- **Camera handover works.** `kContinueView` over Show Player In Inventory's resumable
  session framed the whole body dead centre.
- **Boxes draw** in both columns at the stage positions, scaled correctly on 21:9.
- **Equipment read correctly**: Iron War Axe (right hand), Iron Helmet, Iron Armor,
  Iron Gauntlets, Iron Boots; empty power, left hand, ring, neck; Ring 2 greyed out.
- **SkyUI item list and item card hidden.**
- At zoom 0.82 the feet reach down behind the bottom bar. Either lower the default zoom
  or raise the framing centre. Waiting on the owner's preferred values.
- Item names overflow the 64-unit boxes ("Iron War Axe" cut to "Iron War"). Placeholder
  text only; iteration 2 replaces it with item images.
- No background separation without Menu Studio: expected, the background is Menu Studio's job.
- Not yet tested: G toggle, wheel zoom, settings panel, layout edit, close/reopen.

---

## 2026-12-11: Research before iteration 1 (unverified in-game)

**Show Player In Inventory's camera** (source, v3.0.10)
- Runs a FLICK camera session with `kResumable`, base `kThirdPerson` (or `kOffset` when
  the player is seated). A newer session pauses it instead of ending it, and it resumes when
  that one ends. This is how we take the camera without touching its code.
- It frames the body beside the item list: the framing rect's X comes from the list's right
  edge (`itemList->root` bounds) plus `fFrameShift`. With the list hidden it still frames
  beside where the list was, which is why we take the camera rather than adjust its settings.
- It drives the camera from the menu's `AdvanceMovie` (vfunc 0x5): `FUCK::UpdateCamera` after
  the original call, every frame, paused or not.
- It only frames the player in vanilla menus (inventory, magic, barter, container, gift,
  crafting, book). A brand-new menu would have no character in it.
- It stores its settings in FLICK's per-plugin store; other plugins (Menu Studio) can write
  them, and it reloads on FLICK's settings-saved event.

**FLICK camera API (v10)**
- `kContinueView`: a session over a resumable one with the same subject and base carries on
  its camera exactly (framing, FOV, flags), so the handover can't be seen. On end, the paused
  session eases back to its own framing.
- `SetCameraBodyFraming(client, true, rect, margin)`: rect is -1..1 on both axes, X right,
  Y up; `halfHeight` is half the share of screen height the body fills.
- `SetCameraUpperBody(client, false)` forces head-to-toe framing.

**Menu Studio**
- Its action strip is a FLICK `IWindow` with `kPassInputToGame` set whenever the cursor isn't
  over it, so the game keeps the mouse elsewhere. Our boxes use the same pattern.
- Note from its source: holding input in a FLICK window pauses the Scaleform movie.

- Consequence for us (unverified): while the cursor is over a box, the inventory's
  `AdvanceMovie` may stop, and our camera tick and equipment refresh run from there.
  Harmless while the game is paused; watch for a camera stall in testing.

**Grid Inventory**
- Community Shaders' Frame Generation puts a D3D11-to-D3D12 proxy in place; the backbuffer
  then reads as R10G10B10A2 and is not the presented surface. Matters for iteration 2's
  item images if they read the backbuffer.
- Chroma keying item renders failed on alpha-blended items (veils came out as solid sheets);
  reading the engine's real alpha worked. FLICK's model renderer has a `transparent` option.

**Inventory list paths**
- SkyUI: `_root.Menu_mc.inventoryLists`. Vanilla: `_root.Menu_mc.InventoryLists_mc`.
  Fallback: the engine's `itemList->root`.
