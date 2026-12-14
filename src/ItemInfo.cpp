#include "ItemInfo.h"

#include "IconPack.h"


#include <cctype>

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

		RE::ExtraDataList* ListAt(RE::TESForm* a_form, std::int32_t a_index)
		{
			auto* player  = RE::PlayerCharacter::GetSingleton();
			auto* changes = player ? player->GetInventoryChanges() : nullptr;
			if (!changes || !changes->entryList || a_index < 0) {
				return nullptr;
			}
			for (auto* entry : *changes->entryList) {
				if (!entry || entry->object != a_form || !entry->extraLists) {
					continue;
				}
				std::int32_t i = 0;
				for (auto* list : *entry->extraLists) {
					if (i++ == a_index) {
						return list;
					}
				}
			}
			return nullptr;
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
			auto* list = ListAt(form, a_listIndex);
			card.tier  = TierOf(form, list);
			card.type  = TypeName(form);

			if (auto* weapon = form->As<RE::TESObjectWEAP>()) {
				if (const auto damage = weapon->GetAttackDamage(); damage > 0) {
					card.stats.emplace_back("Damage", std::to_string(damage));
				}
			} else if (auto* armor = form->As<RE::TESObjectARMO>()) {
				if (const float rating = armor->GetArmorRating(); rating > 0.0f) {
					card.stats.emplace_back("Armor", Number(rating));
				}
			} else if (auto* ammo = form->As<RE::TESAmmo>()) {
				if (const float damage = ammo->GetRuntimeData().data.damage; damage > 0.0f) {
					card.stats.emplace_back("Damage", Number(damage));
				}
			}
			if (form->Is(RE::FormType::Weapon) || form->Is(RE::FormType::Armor) || form->Is(RE::FormType::Light) ||
				form->Is(RE::FormType::Ammo)) {
				card.stats.emplace_back("Weight", Number(form->GetWeight()));
				card.stats.emplace_back("Value", std::to_string(form->GetGoldValue()));
			}

			if (auto* spell = form->As<RE::SpellItem>()) {
				AddEffects(card, spell);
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
		case Tier::kMythic:    return "Mythic";
		case Tier::kLegendary: return "Legendary";
		case Tier::kEpic:      return "Epic";
		case Tier::kRare:      return "Rare";
		case Tier::kUncommon:  return "Uncommon";
		default:               return "Common";
		}
	}

	Tier TierOf(RE::TESForm* a_form, RE::ExtraDataList* a_list)
	{
		(void)a_list;  // enchantment doesn't change the tier, as in the icon pack
		if (!a_form) {
			return Tier::kCommon;
		}
		// the icon pack's folder for the item's picture, so the box matches the picture
		if (const auto found = IconPack::Find(a_form); found.tier >= 0 && found.tier <= std::to_underlying(Tier::kMythic)) {
			return static_cast<Tier>(found.tier);
		}
		if (a_form->Is(RE::FormType::Shout)) {
			return Tier::kMythic;
		}
		if (auto* spell = a_form->As<RE::SpellItem>()) {
			return SpellTier(spell);
		}
		// the icon pack's rules, by material keyword. honed falmer before falmer
		if (HasKeywordLike(a_form, { "DaedricArtifact" })) {
			return Tier::kMythic;
		}
		if (HasKeywordLike(a_form, { "MaterialDaedric", "MaterialDragon" })) {
			return Tier::kLegendary;
		}
		if (HasKeywordLike(a_form, { "MaterialEbony", "MaterialStalhrim" })) {
			return Tier::kEpic;
		}
		auto* weapon = a_form->As<RE::TESObjectWEAP>();
		if (HasKeywordLike(a_form, { "MaterialGlass", "MaterialNordic", "MaterialBlades", "Honed", "MaterialDawnguard" }) ||
			(weapon && weapon->GetWeaponType() == RE::WEAPON_TYPE::kCrossbow)) {
			return Tier::kRare;
		}
		if (HasKeywordLike(a_form, { "MaterialOrcish", "MaterialDwarven", "MaterialElven", "MaterialScaled", "MaterialFalmer", "MaterialSilver",
				"MaterialForsworn", "MaterialSteelPlate", "MaterialBonemold", "MaterialChitin" })) {
			return Tier::kUncommon;
		}
		return Tier::kCommon;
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
		return fmt::format(R"({{"formID":{},"listIndex":{},"name":{},"tier":{},"tierName":{},"type":{},"stats":[{}],"effects":[{}],"description":{}}})",
			card.formID, card.listIndex, Quote(card.name), std::to_underlying(card.tier), Quote(TierName(card.tier)), Quote(card.type), stats,
			effects, Quote(card.description));
	}
}
