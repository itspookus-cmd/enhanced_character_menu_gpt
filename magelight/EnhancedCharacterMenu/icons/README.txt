Enhanced Character Menu - icon pack
===================================

Item pictures go anywhere in this folder. For each item the first match is shown:

  1. icons/<plugin>/<form ID>.png      one exact item, e.g. icons/Skyrim.esm/012EB7.png (Iron Sword)
  2. a file named after the item        Daedric_Sword.png, "Mehrunes Razor.png" - in any folder under icons/.
                                        Case, spaces, underscores and punctuation don't matter.
  3. the name without " of ..."         Steel_Battleaxe.png also covers "Steel Battleaxe of Fiery Souls"
  4. icons/types/<type>.png             every item of a type, e.g. icons/types/weap_sword.png

- .png, .jpg and .webp all work, square, about 256-300 px. A picture fills its whole box.
- Tiers: a picture in a folder named for a tier (e.g. "2 Legendary") gives the item that tier, so the
  box and its card take the tier's colour. Words looked for: Mythic, Legendary, Epic, Rare, Uncommon,
  Common. Items without a picture are tiered by material.
- Form IDs: the six hex digits without the plugin's load order (the last six of 0x02012EB7), as xEdit
  shows them; for a light plugin, the last three.

Types for icons/types/: weap_dagger, weap_sword, weap_waraxe, weap_mace, weap_greatsword, weap_battleaxe,
weap_warhammer, weap_bow, weap_crossbow, weap_staff, weap_other, armor_head, armor_hood, armor_circlet,
armor_body_heavy, armor_body_light, armor_cloth, armor_hands, armor_gloves, armor_feet, armor_shoes,
armor_shield, armor_amulet, armor_ring, armor_accessory, misc_tool (torches), misc (spells, powers, shouts).

In game, F7 > Enhanced Character Menu > Item pictures > "Write the icon list" writes icon-list.csv
next to this folder: every weapon, armour, torch, spell, power and shout in your load order, its tier,
and which picture it gets (and how it was found), so you can see what's still missing. New pictures
show the next time the inventory opens.

"Skyrim Weapon Icons" is the owner's pack of 250 vanilla and DLC weapons (see its README.txt).
