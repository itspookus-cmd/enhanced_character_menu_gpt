# Character menu verification

Run the three checks in the README from the repository root. The C++ test
uses the same display, identity and quality functions as the plugin. The Node
test runs the page against a minimal DOM and a simulated Magelight bridge.
The Python test checks icon paths, image headers, aliases and rarity keys.
None of these tests launches Skyrim.

## Windows and in-game checks still required

1. Build the release preset with both submodules checked out. Install the DLL
   and Magelight folder from the same commit into a separate MO2 test profile.
   Disable the previous menu build in that profile.
2. Open inventory with a small loadout, then with a large inventory. Confirm
   six slots on each side and a centred, full-body character. Test G, Tab,
   Escape and reopening. Verify that cursor, camera and preview return.
3. In a test copy, temporarily omit the screen page and restart. Verify that
   the regular inventory remains usable. Restore the page and restart. Also
   test an input refusal while another overlay holds focus.
4. Carry two identically named items with different improvements. Favourite
   one and equip the other. Confirm the correct star, numeral and card after
   sorting, switching menus and losing one copy. A stale action should do nothing.
5. Change ammo and check stack counts. Test one potion and one food item.
   Confirm the effect and a decrease of exactly one. Hold E to check repeat
   suppression. Verify that poisons remain outside these two grids.
6. Check a translated artifact and each available Chillrend variant. Verify
   Legendary for Chillrend and Mythic for Ebony Mail. Change a rule in a test
   profile and use Look for new pictures. Check that the new colour appears.
7. Profile the idle screen and after an equip. The inventory has a 750 ms
   periodic refresh plus explicit invalidations. Player and layout updates
   are checked at most every 100 ms while the equipment snapshot is unchanged.
   The icon directory is scanned on first use and explicit reload.

## Form ID references

- https://nonopy.com/daedric-artifacts/
- https://skyrimcommands.com/item/chillrend
- https://skyrim.fandom.com/wiki/Staff_of_Magnus_(item)

Use the original plugin and local ID in forms.csv. Each ID aliases a catalogue
name for rule and artwork lookup. The character screen preserves the player's
localized display name. Unmapped names can still depend on English artwork keys.
