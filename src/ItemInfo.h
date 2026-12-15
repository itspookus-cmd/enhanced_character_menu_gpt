#pragma once

// What the tiles and the hover card say about an item: its rarity (the frame's colour), its smithing quality (a Roman
// numeral), whether it's enchanted (a star), a type line, stats, enchantment effects and the item's own description.
//
// Rarity follows the owner's guide (docs/Skyrim-Rarity-Guide.txt). For an item, the first that applies:
//   1. a hand-picked exception, by the base item's name: rarity.csv in the mod's folder (Mythic artifacts, Chillrend...).
//      A custom name never changes rarity: the base item's name is the one looked up
//   2. a Daedric artifact keyword: Mythic
//   3. its material, by keyword or by the material's name in the base name, the most specific first:
//        Rare       steel plate (before steel)
//        Legendary  daedric, dragonplate, dragonscale, dragonbone
//        Epic       glass, ebony
//        Rare       silver, dwarven, elven, orcish; and, not in the guide, scaled and falmer
//        Uncommon   imperial, steel, leather, Ancient Nord
//        Common     iron, hide, fur, studded; and, not in the guide, wood and forsworn
//      clothing and jewellery have no material
//   4. named fallbacks in rarity.csv, for clothing, jewellery, staves and named items
//   5. Unclassified: a neutral frame, kept apart from Common
// Spells and shouts keep their own scale (by skill level; shouts Mythic). Enchantment never raises rarity.
//
// Smithing quality: the copy's tempering, from the game's item health and its fHealthDataValue1-6 settings: Fine I,
// Superior II, Exquisite III, Flawless IV, Epic V, Legendary VI (higher still shows VI). Items that can't be improved
// (clothing, jewellery, spells) have none.
namespace ECM::ItemInfo
{
	enum class Tier : std::uint8_t
	{
		kCommon,
		kUncommon,
		kRare,
		kEpic,
		kLegendary,
		kMythic,
		kUnclassified  // no rule places it yet
	};

	[[nodiscard]] const char* TierName(Tier a_tier);

	// for sorting: Mythic highest, Common lowest, Unclassified below Common
	[[nodiscard]] int TierRank(Tier a_tier);

	// rarity.csv: reads the hand-picked exceptions. main thread, on each inventory open
	void LoadRarityList();

	inline constexpr int MAX_QUALITY = 6;

	// the copy's smithing quality: 0 unimproved, 1 Fine ... 6 Legendary. main thread
	[[nodiscard]] int QualityOf(RE::TESForm* a_form, RE::ExtraDataList* a_list);
	[[nodiscard]] const char* QualityName(int a_quality);

	// the copy has an enchantment, its own or the base item's
	[[nodiscard]] bool IsEnchanted(RE::TESForm* a_form, RE::ExtraDataList* a_list);

	// main thread. a_list: the inventory copy's extra data, for its enchantment, or nullptr
	[[nodiscard]] Tier TierOf(RE::TESForm* a_form, RE::ExtraDataList* a_list = nullptr);

	// "War Axe", "Heavy Helmet", "Destruction Spell", "Shout"... main thread
	[[nodiscard]] std::string TypeName(RE::TESForm* a_form);

	struct Card
	{
		RE::FormID                                       formID    = 0;
		std::int32_t                                     listIndex = -1;
		std::string                                      name;
		Tier                                             tier = Tier::kCommon;
		int                                              quality   = 0;
		bool                                             enchanted = false;
		std::string                                      type;
		std::string                                      statLabel;  // "Damage" or "Armor", as the inventory shows it, for comparing
		float                                            statValue = 0.0f;
		std::vector<std::pair<std::string, std::string>> stats;    // label, value
		std::vector<std::string>                         effects;  // enchantment or spell effects, as the game words them
		std::string                                      description;
	};

	// the card of one item as JSON for the page: {formID, listIndex, name, tier, tierName, quality, qualityName, enchanted, type,
	// statLabel, statValue, stats:[[label, value]], effects:[], description}. a_listIndex: which of the inventory's copies, for its enchantment; -1 for the base item. main thread
	[[nodiscard]] std::string CardJson(RE::FormID a_formID, std::int32_t a_listIndex, const std::string& a_name);

	// Grid Inventory's category names for an item ("weap_sword", "armor_head"...), used for the icon pack's fallbacks
	[[nodiscard]] const char* Category(RE::TESForm* a_form);

	// JSON helpers
	[[nodiscard]] std::string Quote(std::string_view a_text);
}
