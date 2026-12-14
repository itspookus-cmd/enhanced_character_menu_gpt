#pragma once

// What the tiles and the hover card say about an item: a tier (the tile's colour), a type line ("Legendary War Axe"),
// stats, enchantment effects and the item's own description.
//
// The tiers are the owner's icon pack's (Skyrim Weapon Icons/README.txt). An item whose picture sits in a tier's folder
// ("2 Legendary") takes that tier, so the box matches the picture's background. Anything else is tiered by its material
// keywords, by the pack's own rules (weapon_tiers.csv):
//   Mythic     Daedric artifacts; shouts; master spells
//   Legendary  daedric, dragonbone, dragonplate, dragonscale; powers; expert spells
//   Epic       ebony, stalhrim; adept spells
//   Rare       glass, Nordic, Blades, honed Ancient Nord and Falmer, Dawnguard, crossbows; apprentice spells
//   Uncommon   orcish, dwarven, elven, scaled, falmer, silver, forsworn, steel plate and the like
//   Common     everything else (iron, steel, Ancient Nord, imperial, hide, leather...); novice spells
// Enchantment doesn't change the tier. Keyword names are matched in part, so mods that reuse the game's keywords fit.
namespace ECM::ItemInfo
{
	enum class Tier : std::uint8_t
	{
		kCommon,
		kUncommon,
		kRare,
		kEpic,
		kLegendary,
		kMythic
	};

	[[nodiscard]] const char* TierName(Tier a_tier);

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
		std::string                                      type;
		std::vector<std::pair<std::string, std::string>> stats;    // label, value
		std::vector<std::string>                         effects;  // enchantment or spell effects, as the game words them
		std::string                                      description;
	};

	// the card of one item as JSON for the page: {formID, listIndex, name, tier, tierName, type, stats:[[label, value]], effects:[],
	// description}. a_listIndex: which of the inventory's copies, for its enchantment; -1 for the base item. main thread
	[[nodiscard]] std::string CardJson(RE::FormID a_formID, std::int32_t a_listIndex, const std::string& a_name);

	// Grid Inventory's category names for an item ("weap_sword", "armor_head"...), used for the icon pack's fallbacks
	[[nodiscard]] const char* Category(RE::TESForm* a_form);

	// JSON helpers
	[[nodiscard]] std::string Quote(std::string_view a_text);
}
