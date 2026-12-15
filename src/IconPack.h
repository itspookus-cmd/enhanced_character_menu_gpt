#pragma once

// Item pictures from an icon pack: image files anywhere under Data/Magelight/EnhancedCharacterMenu/icons/, shown by the page.
// The pictures are transparent; the page puts the item's rarity colour behind them (ItemInfo::TierOf).
//
// For each item the first match is used:
//   1. icons/<plugin>/<local form ID>.png   one exact item: icons/Skyrim.esm/012EB7.png (Iron Sword)
//   2. a name in an index.csv               the shipped Northglass pack lists each item's picture in icons/Northglass/index.csv:
//                                           name,file (relative to the index folder)
//   3. a file named after the item          Daedric_Sword.png, "Mehrunes Razor.png": case, spaces, underscores and
//                                           punctuation don't matter, and the file can be in any folder under icons/
//   4. 2 and 3 without " of ..."            Steel_Battleaxe.png for "Steel Battleaxe of Fiery Souls"
//   5. icons/types/<category>.png           every item of a kind: icons/types/weap_sword.png
// .png, .jpg and .webp all work.
//
// "Write the icon list" in the settings writes every item, and what it would show, to icon-list.csv.
namespace ECM::IconPack
{
	inline constexpr const char* ROOT = "Data/Magelight/EnhancedCharacterMenu";

	// lists the pack's files. on first open or explicit reload. main thread
	void Rescan();
	[[nodiscard]] std::string CanonicalName(RE::TESForm* form);

	struct Found
	{
		std::string path;      // from the mod's folder, "icons/Northglass/Armor/Head/Daedric_Helmet.png"; empty for none
		const char* how  = "";  // "form ID", "index", "name", "index without of", "name without of", "type"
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

	// "Mehrunes' Razor" and "Mehrunes_Razor" both become "mehrunesrazor": how names are matched
	[[nodiscard]] std::string NameKey(std::string_view a_text);
}
