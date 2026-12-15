#include "ItemInfo.h"

#include "IconPack.h"
#include "Equipment.h"


#include <cctype>
#include <filesystem>
#include <fstream>

namespace ECM::ItemInfo
{
	namespace
	{
		bool Contains(std::string_view a_text, std::string_view a_part)
		{
			if (a_part.size() > a_text.size()) {
				return false;
			}
			for (std::size_t i = 0; i + a_part.size() <= a_text.size(); ++i) {
				if (_strnicmp(a_text.data() + i, a_part.data(), a_part.size()) == 0) {
					return true;
				}
			}
			return false;
		}

		// true if any of the form's keywords' editor IDs contains any of a_parts
		bool HasKeywordLike(RE::TESForm* a_form, std::initializer_list<std::string_view> a_parts)
		{
			auto* keywords = a_form ? a_form->As<RE::BGSKeywordForm>() : nullptr;
			if (!keywords) {
				return false;
			}
			for (std::uint32_t i = 0; i < keywords->numKeywords; ++i) {
				const auto* keyword = keywords->keywords[i];
				const char* id      = keyword ? keyword->GetFormEditorID() : nullptr;
				if (!id || !*id) {
					continue;
				}
				for (const auto part : a_parts) {
					if (Contains(id, part)) {
						return true;
					}
				}
			}
			return false;
		}

		RE::EnchantmentItem* EnchantmentOf(RE::TESForm* a_form, RE::ExtraDataList* a_list)
		{
			if (a_list) {
				if (const auto* extra = a_list->GetByType<RE::ExtraEnchantment>(); extra && extra->enchantment) {
					return extra->enchantment;
				}
			}
			if (auto* enchantable = a_form ? a_form->As<RE::TESEnchantableForm>() : nullptr) {
				return enchantable->formEnchanting;
			}
			return nullptr;
		}

		// ---- rarity: the owner's guide (docs/Skyrim-Rarity-Guide.txt)

		// hand-picked exceptions, by the base item's name key (IconPack::NameKey). from rarity.csv; these if it's missing
		std::mutex                            g_rarityLock;
		std::unordered_map<std::string, Tier> g_exceptions;

		const std::vector<std::pair<std::string_view, Tier>>& BuiltInExceptions()
		{
			static const std::vector<std::pair<std::string_view, Tier>> list{
				{ "Dawnbreaker", Tier::kMythic }, { "Ebony Blade", Tier::kMythic }, { "Mace of Molag Bal", Tier::kMythic },
				{ "Mehrunes' Razor", Tier::kMythic }, { "Volendrung", Tier::kMythic }, { "Wabbajack", Tier::kMythic },
				{ "Sanguine Rose", Tier::kMythic }, { "Skull of Corruption", Tier::kMythic }, { "Staff of Magnus", Tier::kMythic },
				{ "Ebony Mail", Tier::kMythic }, { "Savior's Hide", Tier::kMythic }, { "Spellbreaker", Tier::kMythic },
				{ "Masque of Clavicus Vile", Tier::kMythic }, { "Ring of Hircine", Tier::kMythic }, { "Ring of Namira", Tier::kMythic },
				{ "Chillrend", Tier::kLegendary },
			};
			return list;
		}

		std::optional<Tier> TierFromWord(std::string_view a_word)
		{
			std::string lower;
			for (const char c : a_word) {
				if (!std::isspace(static_cast<unsigned char>(c))) {
					lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
				}
			}
			for (const auto tier : { Tier::kCommon, Tier::kUncommon, Tier::kRare, Tier::kEpic, Tier::kLegendary, Tier::kMythic, Tier::kUnclassified }) {
				std::string name = TierName(tier);
				std::ranges::transform(name, name.begin(), [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
				if (lower == name) {
					return tier;
				}
			}
			return std::nullopt;
		}

		struct MaterialRule
		{
			std::string_view keyword;  // part of a material keyword's editor ID
			std::string_view word;     // the material's name, as it appears in item names; empty for none
			Tier             tier;
		};

		// the most specific first: steel plate before steel, Ancient Nord before iron
		constexpr std::array<MaterialRule, 23> MATERIALS{ {
			{ "MaterialSteelPlate", "Steel Plate", Tier::kRare },
			{ "MaterialDaedric", "Daedric", Tier::kLegendary },
			{ "MaterialDragonplate", "Dragonplate", Tier::kLegendary },
			{ "MaterialDragonscale", "Dragonscale", Tier::kLegendary },
			{ "MaterialDragonbone", "Dragonbone", Tier::kLegendary },
			{ "MaterialGlass", "Glass", Tier::kEpic },
			{ "MaterialEbony", "Ebony", Tier::kEpic },
			{ "MaterialSilver", "Silver", Tier::kRare },
			{ "MaterialDwarven", "Dwarven", Tier::kRare },
			{ "MaterialElven", "Elven", Tier::kRare },
			{ "MaterialOrcish", "Orcish", Tier::kRare },
			{ "MaterialScaled", "Scaled", Tier::kRare },   // not in the guide: light armour between elven and glass
			{ "MaterialFalmer", "Falmer", Tier::kRare },   // not in the guide: weapons and armour near dwarven
			{ "MaterialDraugr", "Ancient Nord", Tier::kUncommon },
			{ "MaterialImperial", "Imperial", Tier::kUncommon },
			{ "MaterialSteel", "Steel", Tier::kUncommon },
			{ "MaterialLeather", "Leather", Tier::kUncommon },
			{ "MaterialIron", "Iron", Tier::kCommon },
			{ "MaterialHide", "Hide", Tier::kCommon },
			{ "MaterialFur", "Fur", Tier::kCommon },
			{ "MaterialStudded", "Studded", Tier::kCommon },
			{ "MaterialWood", "", Tier::kCommon },          // not in the guide: hunting and long bows
			{ "MaterialForsworn", "Forsworn", Tier::kCommon },  // not in the guide
		} };

		// the material's name as a whole word in the item's name: "Steel Sword", not "Steelfeathers"
		bool NameHasWord(std::string_view a_name, std::string_view a_word)
		{
			if (a_word.empty() || a_word.size() > a_name.size()) {
				return false;
			}
			for (std::size_t i = 0; i + a_word.size() <= a_name.size(); ++i) {
				if (_strnicmp(a_name.data() + i, a_word.data(), a_word.size()) != 0) {
					continue;
				}
				const bool startOk = i == 0 || !std::isalpha(static_cast<unsigned char>(a_name[i - 1]));
				const auto end     = i + a_word.size();
				const bool endOk   = end == a_name.size() || !std::isalpha(static_cast<unsigned char>(a_name[end]));
				if (startOk && endOk) {
					return true;
				}
			}
			return false;
		}

		// weapons and armour have a material; clothing and jewellery don't
		bool HasMaterial(RE::TESForm* a_form)
		{
			if (a_form->Is(RE::FormType::Weapon) || a_form->Is(RE::FormType::Ammo)) {
				return true;
			}
			if (auto* armor = a_form->As<RE::TESObjectARMO>()) {
				return armor->IsHeavyArmor() || armor->IsLightArmor() || armor->IsShield();
			}
			return false;
		}

		std::optional<Tier> MaterialTier(RE::TESForm* a_form)
		{
			if (!HasMaterial(a_form)) {
				return std::nullopt;
			}
			const char* name = a_form->GetName();
			for (const auto& rule : MATERIALS) {
				if (HasKeywordLike(a_form, { rule.keyword }) || (name && NameHasWord(name, rule.word))) {
					return rule.tier;
				}
			}
			return std::nullopt;
		}

		// the game's quality thresholds: fHealthDataValue1-6, item health from which Fine ... Legendary start
		const std::array<float, MAX_QUALITY>& QualityThresholds()
		{
			static const auto thresholds = [] {
				std::array<float, MAX_QUALITY> out{};
				auto*                          settings = RE::GameSettingCollection::GetSingleton();
				for (int i = 0; i < MAX_QUALITY; ++i) {
					float value = 1.1f + 0.1f * static_cast<float>(i);
					if (settings) {
						const auto name = fmt::format("fHealthDataValue{}", i + 1);
						if (auto* setting = settings->GetSetting(name.c_str()); setting && setting->GetType() == RE::Setting::Type::kFloat) {
							const float read = setting->GetFloat();
							value            = read < 1.0f ? 1.0f + read : read;  // stored as 0.1 or as 1.1
						}
					}
					out[static_cast<std::size_t>(i)] = value;
				}
				logger::info("[Rarity] quality thresholds {:.2f} {:.2f} {:.2f} {:.2f} {:.2f} {:.2f}", out[0], out[1], out[2], out[3], out[4], out[5]);
				return out;
			}();
			return thresholds;
		}

		Tier SpellTier(RE::SpellItem* a_spell)
		{
			using T = RE::MagicSystem::SpellType;
			switch (a_spell->GetSpellType()) {
			case T::kPower:
			case T::kLesserPower:
			case T::kVoicePower:
				return Tier::kLegendary;
			default:
				break;
			}
			// by the hardest effect's skill level: novice, apprentice, adept, expert, master
			std::int32_t level = 0;
			for (const auto* effect : a_spell->effects) {
				if (effect && effect->baseEffect) {
					level = std::max(level, effect->baseEffect->GetMinimumSkillLevel());
				}
			}
			if (level >= 100) {
				return Tier::kMythic;
			}
			if (level >= 75) {
				return Tier::kLegendary;
			}
			if (level >= 50) {
				return Tier::kEpic;
			}
			if (level >= 25) {
				return Tier::kRare;
			}
			return Tier::kCommon;
		}

		std::string SkillName(RE::ActorValue a_skill)
		{
			switch (a_skill) {
			case RE::ActorValue::kAlteration:  return "Alteration";
			case RE::ActorValue::kConjuration: return "Conjuration";
			case RE::ActorValue::kDestruction: return "Destruction";
			case RE::ActorValue::kIllusion:    return "Illusion";
			case RE::ActorValue::kRestoration: return "Restoration";
			default:                           return {};
			}
		}

		std::string Number(float a_value)
		{
			return std::abs(a_value - std::round(a_value)) < 0.05f ? fmt::format("{:.0f}", a_value) : fmt::format("{:.1f}", a_value);
		}

		// the effect's own wording with its numbers in, as the game shows it: "<mag>" and "<dur>" filled, other tags cut
		std::string EffectText(const RE::Effect* a_effect)
		{
			const auto* base = a_effect->baseEffect;
			std::string text = base->magicItemDescription.c_str() ? base->magicItemDescription.c_str() : "";
			if (text.empty()) {
				const char* name = base->GetFullName();
				text             = name && *name ? name : "";
				if (!text.empty() && a_effect->effectItem.magnitude > 0.0f) {
					text += fmt::format(" {}", Number(a_effect->effectItem.magnitude));
				}
				return text;
			}
			std::string out;
			for (std::size_t i = 0; i < text.size();) {
				if (text[i] == '<') {
					const auto close = text.find('>', i);
					if (close == std::string::npos) {
						break;
					}
					const auto tag = text.substr(i + 1, close - i - 1);
					if (_stricmp(tag.c_str(), "mag") == 0) {
						out += Number(a_effect->effectItem.magnitude);
					} else if (_stricmp(tag.c_str(), "dur") == 0) {
						out += std::to_string(a_effect->effectItem.duration);
					}
					i = close + 1;
				} else {
					out += text[i++];
				}
			}
			return out;
		}

		void AddEffects(Card& a_card, RE::MagicItem* a_item)
		{
			if (!a_item) {
				return;
			}
			for (const auto* effect : a_item->effects) {
				if (!effect || !effect->baseEffect) {
					continue;
				}
				if (effect->baseEffect->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kHideInUI)) {
					continue;
				}
				if (auto text = EffectText(effect); !text.empty()) {
					a_card.effects.push_back(std::move(text));
				}
			}
		}

		Card Build(RE::FormID a_formID, std::int32_t a_listIndex, const std::string& a_name)
		{
			Card card;
			card.formID    = a_formID;
			card.listIndex = a_listIndex;
			card.name      = a_name;

			auto* form = RE::TESForm::LookupByID(a_formID);
			if (!form) {
				return card;
			}
			auto* list      = Equipment::ResolveCopy(form, a_listIndex);
			card.tier       = TierOf(form, list);
			card.quality    = QualityOf(form, list);
			card.enchanted  = IsEnchanted(form, list);
			card.type       = TypeName(form);

			// damage and armour as the inventory shows them: this copy's tempering, the player's skill and perks
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* object = form->As<RE::TESBoundObject>();
			const auto shown = [&](bool a_weapon) {
				RE::InventoryEntryData entry{ object, 1 };
				if (list) {
					entry.AddExtraList(list);  // borrowed: the entry's destructor frees only its list, not the extra data
				}
				return a_weapon ? player->GetDamage(&entry) : player->GetArmorValue(&entry);
			};
			if (auto* weapon = form->As<RE::TESObjectWEAP>()) {
				const float damage = player && object ? shown(true) : static_cast<float>(weapon->GetAttackDamage());
				if (damage > 0.0f) {
					card.statLabel = "Damage";
					card.statValue = std::round(damage);
					card.stats.emplace_back("Damage", Number(card.statValue));
				}
			} else if (auto* armor = form->As<RE::TESObjectARMO>()) {
				const float rating = player && object && HasMaterial(armor) ? shown(false) : armor->GetArmorRating();
				if (rating > 0.0f) {
					card.statLabel = "Armor";
					card.statValue = std::round(rating);
					card.stats.emplace_back("Armor", Number(card.statValue));
				}
			} else if (auto* ammo = form->As<RE::TESAmmo>()) {
				if (const float damage = ammo->GetRuntimeData().data.damage; damage > 0.0f) {
					card.stats.emplace_back("Damage", Number(damage));
				}
			}
			if (form->Is(RE::FormType::Weapon) || form->Is(RE::FormType::Armor) || form->Is(RE::FormType::Light) ||
				form->Is(RE::FormType::Ammo) || form->Is(RE::FormType::AlchemyItem)) {
				card.stats.emplace_back("Weight", Number(form->GetWeight()));
				card.stats.emplace_back("Value", std::to_string(form->GetGoldValue()));
			}

			if (auto* spell = form->As<RE::SpellItem>()) {
				AddEffects(card, spell);
			} else if (auto* potion = form->As<RE::AlchemyItem>()) {
				AddEffects(card, potion);
			} else if (auto* shout = form->As<RE::TESShout>()) {
				for (const auto& word : shout->variations) {
					if (word.word) {
						const char* name = word.word->GetFullName();
						if (name && *name) {
							card.effects.emplace_back(name);
						}
					}
				}
			} else {
				AddEffects(card, EnchantmentOf(form, list));
			}

			if (auto* description = form->As<RE::TESDescription>()) {
				RE::BSString text;
				description->GetDescription(text, form);
				if (!text.empty()) {
					card.description = text.c_str();
				}
			}
			return card;
		}

	}

	const char* TierName(Tier a_tier)
	{
		switch (a_tier) {
		case Tier::kMythic:       return "Mythic";
		case Tier::kLegendary:    return "Legendary";
		case Tier::kEpic:         return "Epic";
		case Tier::kRare:         return "Rare";
		case Tier::kUncommon:     return "Uncommon";
		case Tier::kUnclassified: return "Unclassified";
		default:                  return "Common";
		}
	}

	int TierRank(Tier a_tier)
	{
		return a_tier == Tier::kUnclassified ? -1 : static_cast<int>(std::to_underlying(a_tier));
	}

	void LoadRarityList()
	{
		std::unordered_map<std::string, Tier> exceptions;
		const auto      path = std::filesystem::path(IconPack::ROOT) / "rarity.csv";
		std::error_code ec;
		std::ifstream   in(path, std::ios::binary);
		if (in) {
			std::string line;
			std::size_t number = 0, skipped = 0;
			while (std::getline(in, line)) {
				++number;
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				if (number == 1 && line.starts_with("\xEF\xBB\xBF")) {
					line.erase(0, 3);
				}
				if (line.empty() || line.front() == '#') {
					continue;
				}
				// name,rarity: the name may hold commas, the rarity can't
				const auto comma = line.rfind(',');
				const auto tier  = comma == std::string::npos ? std::nullopt : TierFromWord(std::string_view(line).substr(comma + 1));
				std::string name = comma == std::string::npos ? std::string{} : line.substr(0, comma);
				if (name.size() >= 2 && name.front() == '"' && name.back() == '"') {
					name = name.substr(1, name.size() - 2);
				}
				if (!tier || name.empty() || _stricmp(name.c_str(), "name") == 0) {
					if (_stricmp(line.c_str(), "name,rarity") != 0) {
						++skipped;
						logger::warn("[Rarity] rarity.csv line {} not understood: {}", number, line);
					}
					continue;
				}
				exceptions[IconPack::NameKey(name)] = *tier;
			}
			logger::info("[Rarity] rarity.csv: {} exceptions{}", exceptions.size(), skipped ? fmt::format(", {} lines skipped", skipped) : "");
		} else {
			for (const auto& [name, tier] : BuiltInExceptions()) {
				exceptions[IconPack::NameKey(name)] = tier;
			}
			logger::info("[Rarity] no rarity.csv: {} built-in exceptions", exceptions.size());
		}
		std::scoped_lock lock{ g_rarityLock };
		g_exceptions = std::move(exceptions);
	}

	Tier TierOf(RE::TESForm* a_form, RE::ExtraDataList* a_list)
	{
		(void)a_list;  // a copy's enchantment or custom name never changes its rarity
		if (!a_form) {
			return Tier::kUnclassified;
		}
		if (a_form->Is(RE::FormType::Shout)) {
			return Tier::kMythic;
		}
		if (auto* spell = a_form->As<RE::SpellItem>()) {
			return SpellTier(spell);
		}
		// 1. hand-picked, by the base item's name
		if (const char* name = a_form->GetName(); name && *name) {
			std::scoped_lock lock{ g_rarityLock };
			if (const auto it = g_exceptions.find(IconPack::NameKey(name)); it != g_exceptions.end()) {
				return it->second;
			}
		}
		// 2. Daedric artifacts
		if (HasKeywordLike(a_form, { "DaedricArtifact" })) {
			return Tier::kMythic;
		}
		// 3. material
		if (const auto tier = MaterialTier(a_form)) {
			return *tier;
		}
		// 4. the icon pack's tier for the name
		if (const auto found = IconPack::Find(a_form); found.tier >= 0 && found.tier <= std::to_underlying(Tier::kMythic)) {
			return static_cast<Tier>(found.tier);
		}
		return Tier::kUnclassified;
	}

	int QualityOf(RE::TESForm* a_form, RE::ExtraDataList* a_list)
	{
		if (!a_form || !a_list || !HasMaterial(a_form)) {
			return 0;
		}
		const auto* extra = a_list->GetByType<RE::ExtraHealth>();
		if (!extra) {
			return 0;
		}
		int        quality    = 0;
		const auto thresholds = QualityThresholds();
		for (int i = 0; i < MAX_QUALITY; ++i) {
			if (extra->health >= thresholds[static_cast<std::size_t>(i)] - 0.001f) {
				quality = i + 1;
			}
		}
		return quality;
	}

	const char* QualityName(int a_quality)
	{
		switch (a_quality) {
		case 1:  return "Fine";
		case 2:  return "Superior";
		case 3:  return "Exquisite";
		case 4:  return "Flawless";
		case 5:  return "Epic";
		case 6:  return "Legendary";
		default: return "";
		}
	}

	bool IsEnchanted(RE::TESForm* a_form, RE::ExtraDataList* a_list)
	{
		return EnchantmentOf(a_form, a_list) != nullptr;
	}

	std::string TypeName(RE::TESForm* a_form)
	{
		if (!a_form) {
			return {};
		}
		if (auto* weapon = a_form->As<RE::TESObjectWEAP>()) {
			using W = RE::WEAPON_TYPE;
			switch (weapon->GetWeaponType()) {
			case W::kOneHandSword:  return "Sword";
			case W::kOneHandDagger: return "Dagger";
			case W::kOneHandAxe:    return "War Axe";
			case W::kOneHandMace:   return "Mace";
			case W::kTwoHandSword:  return "Greatsword";
			case W::kTwoHandAxe:    return HasKeywordLike(weapon, { "WeapTypeWarhammer" }) ? "Warhammer" : "Battleaxe";
			case W::kBow:           return "Bow";
			case W::kCrossbow:      return "Crossbow";
			case W::kStaff:         return "Staff";
			default:                return "Weapon";
			}
		}
		if (auto* armor = a_form->As<RE::TESObjectARMO>()) {
			using S = RE::BIPED_MODEL::BipedObjectSlot;
			const char* weight = armor->IsHeavyArmor() ? "Heavy " : (armor->IsLightArmor() ? "Light " : "");
			const char* piece  = "Apparel";
			if (armor->IsShield()) {
				piece = "Shield";
			} else if (armor->HasPartOf(S::kBody)) {
				piece = *weight ? "Armor" : "Clothes";
			} else if (armor->HasPartOf(S::kCirclet)) {
				piece = "Circlet";
			} else if (armor->HasPartOf(S::kHead) || armor->HasPartOf(S::kHair)) {
				piece = *weight ? "Helmet" : "Hood";
			} else if (armor->HasPartOf(S::kHands)) {
				piece = *weight ? "Gauntlets" : "Gloves";
			} else if (armor->HasPartOf(S::kFeet)) {
				piece = *weight ? "Boots" : "Shoes";
			} else if (armor->HasPartOf(S::kAmulet)) {
				return "Necklace";
			} else if (armor->HasPartOf(S::kRing)) {
				return "Ring";
			}
			return fmt::format("{}{}", weight, piece);
		}
		if (a_form->Is(RE::FormType::Light)) {
			return "Torch";
		}
		if (auto* potion = a_form->As<RE::AlchemyItem>()) return potion->IsFood() ? "Food" : "Potion";
		if (auto* ammo = a_form->As<RE::TESAmmo>()) {
			return ammo->IsBolt() ? "Bolt" : "Arrow";
		}
		if (a_form->Is(RE::FormType::Shout)) {
			return "Shout";
		}
		if (auto* spell = a_form->As<RE::SpellItem>()) {
			using T = RE::MagicSystem::SpellType;
			switch (spell->GetSpellType()) {
			case T::kPower:       return "Power";
			case T::kLesserPower: return "Lesser Power";
			case T::kVoicePower:  return "Shout";
			default:              break;
			}
			const auto* costliest = spell->GetCostliestEffectItem();
			const auto  school    = costliest && costliest->baseEffect ? SkillName(costliest->baseEffect->GetMagickSkill()) : std::string{};
			return school.empty() ? "Spell" : fmt::format("{} Spell", school);
		}
		return {};
	}

	const char* Category(RE::TESForm* a_form)
	{
		if (!a_form) {
			return "misc";
		}
		// Grid Inventory's CategoryOf (main.cpp), for the kinds the boxes show
		if (auto* weapon = a_form->As<RE::TESObjectWEAP>()) {
			using W = RE::WEAPON_TYPE;
			switch (weapon->GetWeaponType()) {
			case W::kOneHandDagger: return "weap_dagger";
			case W::kOneHandSword:  return "weap_sword";
			case W::kOneHandAxe:    return "weap_waraxe";
			case W::kOneHandMace:   return "weap_mace";
			case W::kTwoHandSword:  return "weap_greatsword";
			case W::kStaff:         return "weap_staff";
			case W::kTwoHandAxe:    return weapon->HasKeywordString("WeapTypeWarhammer") ? "weap_warhammer" : "weap_battleaxe";
			case W::kBow:           return "weap_bow";
			case W::kCrossbow:      return "weap_crossbow";
			default:                return "weap_other";
			}
		}
		if (auto* armor = a_form->As<RE::TESObjectARMO>()) {
			using S = RE::BIPED_MODEL::BipedObjectSlot;
			if (armor->HasPartOf(S::kAmulet)) {
				return "armor_amulet";
			}
			if (armor->HasPartOf(S::kRing)) {
				return "armor_ring";
			}
			// a circlet is slot 42 without a head or hair slot: helmets add 42 only to hide circlets
			if (armor->HasPartOf(S::kCirclet) && !armor->HasPartOf(S::kHead) && !armor->HasPartOf(S::kHair)) {
				return "armor_circlet";
			}
			using A = RE::BGSBipedObjectForm::ArmorType;
			const bool cloth = armor->GetArmorType() == A::kClothing;
			if (armor->HasPartOf(S::kBody)) {
				return armor->GetArmorType() == A::kHeavyArmor ? "armor_body_heavy" : (cloth ? "armor_cloth" : "armor_body_light");
			}
			if (armor->HasPartOf(S::kShield)) {
				return "armor_shield";
			}
			if (armor->HasPartOf(S::kHands)) {
				return cloth ? "armor_gloves" : "armor_hands";
			}
			if (armor->HasPartOf(S::kFeet)) {
				return cloth ? "armor_shoes" : "armor_feet";
			}
			if (armor->HasPartOf(S::kHead) || armor->HasPartOf(S::kHair) || armor->HasPartOf(S::kCirclet)) {
				return cloth ? "armor_hood" : "armor_head";
			}
			return "armor_accessory";
		}
		if (a_form->Is(RE::FormType::Light)) {
			return "misc_tool";
		}
		if (a_form->Is(RE::FormType::Ammo)) {
			return "weap_ammo";
		}
		return "misc";
	}

	std::string Quote(std::string_view a_text)
	{
		std::string out = "\"";
		for (const char c : a_text) {
			switch (c) {
			case '"':  out += "\\\""; break;
			case '\\': out += "\\\\"; break;
			case '\n': out += "\\n"; break;
			case '\r': break;
			case '\t': out += "\\t"; break;
			default:
				if (static_cast<unsigned char>(c) < 0x20) {
					out += fmt::format("\\u{:04x}", static_cast<int>(c));
				} else {
					out += c;
				}
			}
		}
		out += '"';
		return out;
	}

	std::string CardJson(RE::FormID a_formID, std::int32_t a_listIndex, const std::string& a_name)
	{
		const Card  card = Build(a_formID, a_listIndex, a_name);
		std::string stats;
		for (const auto& [label, value] : card.stats) {
			stats += fmt::format("{}[{},{}]", stats.empty() ? "" : ",", Quote(label), Quote(value));
		}
		std::string effects;
		for (const auto& effect : card.effects) {
			effects += fmt::format("{}{}", effects.empty() ? "" : ",", Quote(effect));
		}
		return fmt::format(
			R"({{"formID":{},"listIndex":{},"name":{},"tier":{},"tierName":{},"quality":{},"qualityName":{},"enchanted":{},"type":{},)"
			R"("statLabel":{},"statValue":{:g},"stats":[{}],"effects":[{}],"description":{}}})",
			card.formID, card.listIndex, Quote(card.name), std::to_underlying(card.tier), Quote(TierName(card.tier)), card.quality,
			Quote(QualityName(card.quality)), card.enchanted, Quote(card.type), Quote(card.statLabel), card.statValue, stats,
			effects, Quote(card.description));
	}
}
