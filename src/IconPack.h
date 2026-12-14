#pragma once

// Item pictures from an icon pack: image files anywhere under Data/Magelight/EnhancedCharacterMenu/icons/, shown by the page.
//
// For each item the first match is used:
//   1. icons/<plugin>/<local form ID>.png   one exact item: icons/Skyrim.esm/012EB7.png (Iron Sword)
//   2. a file named after the item          Daedric_Sword.png, "Mehrunes Razor.png": case, spaces, underscores and
//                                           punctuation don't matter, and the file can be in any folder under icons/
//   3. the same without " of ..."           Steel_Battleaxe.png for "Steel Battleaxe of Fiery Souls"
//   4. icons/types/<category>.png           every item of a kind: icons/types/weap_sword.png
// .png, .jpg and .webp all work.
//
// A picture in a folder whose name says a tier ("1 Mythic", "Legendary", "3 Epic", "Rare", "Uncommon", "Common") gives the
// item that tier, so the box's colour matches the picture's own background. See ItemInfo::TierOf.
//
// "Write the icon list" in the settings writes every item, and what it would show, to icon-list.csv.
namespace ECM::IconPack
{
	inline constexpr const char* ROOT = "Data/Magelight/EnhancedCharacterMenu";

	// lists the pack's files. on each inventory open, so new files show without a restart. main thread
	void Rescan();

	struct Found
	{
		std::string path;      // from the mod's folder, "icons/Skyrim Weapon Icons/2 Legendary/Daedric_Sword.png"; empty for none
		int         tier = -1;  // ItemInfo::Tier from the picture's folder name, or -1
		const char* how  = "";  // "form ID", "name", "name without of", "type"
	};

	// the picture for an item. main thread
	[[nodiscard]] Found Find(RE::TESForm* a_form);
	[[nodiscard]] std::string PathFor(RE::TESForm* a_form);

	// the file an item's own picture would have, by form ID, from the mod's folder
	[[nodiscard]] std::string OwnPath(RE::TESForm* a_form);

	// every weapon, armour, torch, spell, power and shout in the load order, and what picture each would show, to
	// Data/Magelight/EnhancedCharacterMenu/icon-list.csv. main thread. returns how many lines, or -1 on failure
	int WriteList();

	[[nodiscard]] std::size_t FileCount();
}
