#include "Equipment.h"
#include "MenuPolicy.h"
#include <chrono>
#include <unordered_map>

#include "IconPack.h"
#include "ItemInfo.h"

// windows.h renames GetObject to GetObjectA, which hides BGSDefaultObjectManager::GetObject
#undef GetObject

namespace ECM::Equipment
{
	namespace
	{
		using BipedSlot = RE::BGSBipedObjectForm::BipedObjectSlot;

		using Clock = std::chrono::steady_clock;
		Clock::time_point g_nextScan{};

		// Never dereference a saved address. Match it only against live inventory lists.
		Policy::Identity Identify(RE::TESForm* form, RE::ExtraDataList* list)
		{
			const auto* uid = list->GetByType<RE::ExtraUniqueID>();
			const auto* health = list->GetByType<RE::ExtraHealth>();
			const auto* effect = list->GetByType<RE::ExtraEnchantment>();
			return { form->GetFormID(), uid ? uid->baseID : 0u,
				static_cast<std::uint16_t>(uid ? uid->uniqueID : 0), uid != nullptr,
				health ? health->health : 1.0f,
				effect && effect->enchantment ? effect->enchantment->GetFormID() : 0u };
		}

		using Copies = std::unordered_map<RE::ExtraDataList*, Policy::Copy>;
		Copies g_copies;
		std::int32_t g_token = 0;

		std::int32_t Existing(RE::TESForm* form, RE::ExtraDataList* list)
		{
			const auto found = g_copies.find(list);
			return found == g_copies.end() ? -1 : found->second.Match(Identify(form, list));
		}

		std::mutex                      g_snapshotLock;
		std::shared_ptr<const Snapshot> g_snapshot = std::make_shared<Snapshot>();

		// main thread only
		std::array<std::vector<Candidate>, Settings::BOX_COUNT> g_candidates;
		std::atomic_bool                                        g_scanDue{ true };

		std::mutex           g_requestLock;
		std::vector<Request> g_requests;

		constexpr std::size_t Index(Slot a_slot) { return static_cast<std::size_t>(a_slot); }

		const RE::BGSEquipSlot* EquipSlot(RE::DEFAULT_OBJECT a_which)
		{
			auto* objects = RE::BGSDefaultObjectManager::GetSingleton();
			return objects ? objects->GetObject<RE::BGSEquipSlot>(a_which) : nullptr;
		}

		std::string BaseName(RE::TESForm* a_form)
		{
			const char* name = a_form ? a_form->GetName() : nullptr;
			return name && *name ? name : fmt::format("[{:08X}]", a_form ? a_form->GetFormID() : 0);
		}

		bool IsTwoHanded(const RE::TESForm* a_form)
		{
			const auto* weapon = a_form ? a_form->As<RE::TESObjectWEAP>() : nullptr;
			return weapon && (weapon->IsTwoHandedSword() || weapon->IsTwoHandedAxe() || weapon->IsBow() || weapon->IsCrossbow());
		}

		// which box an armour piece belongs in. a full outfit that covers the head goes with the body
		std::optional<Slot> ArmorSlot(const RE::TESObjectARMO* a_armor)
		{
			if (a_armor->IsShield()) {
				return Slot::kLeftHand;
			}
			if (a_armor->HasPartOf(BipedSlot::kBody)) {
				return Slot::kChest;
			}
			if (a_armor->HasPartOf(BipedSlot::kHead) || a_armor->HasPartOf(BipedSlot::kHair) || a_armor->HasPartOf(BipedSlot::kCirclet)) {
				return Slot::kHead;
			}
			if (a_armor->HasPartOf(BipedSlot::kHands)) {
				return Slot::kHands;
			}
			if (a_armor->HasPartOf(BipedSlot::kFeet)) {
				return Slot::kFeet;
			}
			if (a_armor->HasPartOf(BipedSlot::kAmulet)) {
				return Slot::kAmulet;
			}
			if (a_armor->HasPartOf(BipedSlot::kRing)) {
				return Slot::kRing;
			}
			return std::nullopt;
		}

		// the boxes an inventory item can go in
		std::vector<Slot> TargetsFor(RE::TESBoundObject* a_object)
		{
			if (const auto* ammo = a_object->As<RE::TESAmmo>()) {
				if (!ammo->GetPlayable()) return {};
				return { Slot::kAmmo };
			}
			if (const auto* potion = a_object->As<RE::AlchemyItem>()) {
				if (potion->IsPoison()) return {};
				return { potion->IsFood() ? Slot::kFood : Slot::kPotions };
			}
			if (const auto* armor = a_object->As<RE::TESObjectARMO>()) {
				if (!armor->GetPlayable()) {
					return {};
				}
				if (const auto slot = ArmorSlot(armor)) {
					return { *slot };
				}
				return {};
			}
			if (const auto* weapon = a_object->As<RE::TESObjectWEAP>()) {
				if (!weapon->GetPlayable() || weapon->IsBound()) {
					return {};
				}
				if (IsTwoHanded(weapon)) {
					return { Slot::kRightHand };
				}
				return { Slot::kRightHand, Slot::kLeftHand };
			}
			if (const auto* light = a_object->As<RE::TESObjectLIGH>()) {
				if (light->CanBeCarried()) {
					return { Slot::kLeftHand };
				}
			}
			return {};
		}

		void AddInventory(RE::PlayerCharacter* a_player, std::array<std::vector<Candidate>, Settings::BOX_COUNT>& a_out)
		{
			Copies live;
			auto inventory = a_player->GetInventory([](RE::TESBoundObject& a_object) {
				return a_object.Is(RE::FormType::Armor) || a_object.Is(RE::FormType::Weapon) || a_object.Is(RE::FormType::Light) ||
				       a_object.Is(RE::FormType::Ammo) || a_object.Is(RE::FormType::AlchemyItem);
			});

			for (auto& [object, data] : inventory) {
				auto& [count, entry] = data;
				if (!object || count <= 0 || !entry) {
					continue;
				}
				const auto targets = TargetsFor(object);
				if (targets.empty()) {
					continue;
				}
				const std::string icon = IconPack::PathFor(object);
				const auto tier = std::to_underlying(ItemInfo::TierOf(object));

				auto add = [&](const Candidate& a_base, bool a_wornRight, bool a_wornLeft) {
					for (const Slot slot : targets) {
						Candidate c = a_base;
						switch (slot) {
						case Slot::kAmmo: c.equipped = object == a_player->GetCurrentAmmo(); break;
						case Slot::kRightHand: c.equipped = a_wornRight; break;
						case Slot::kLeftHand:  c.equipped = a_wornLeft || (a_wornRight && !object->Is(RE::FormType::Weapon)); break;
						default:               c.equipped = a_wornRight || a_wornLeft; break;
						}
						a_out[Index(slot)].push_back(std::move(c));
					}
				};

				// each extra list is a distinct copy: tempered, enchanted, renamed, or worn
				std::int32_t listed = 0;
				if (entry->extraLists) {
					for (auto* xList : *entry->extraLists) {
						if (xList) {
							const std::int32_t n = std::max(1, xList->GetCount());
							listed += n;

							Candidate c;
							c.formID    = object->GetFormID();
							c.count     = n;
							auto token = Existing(object, xList);
							if (token < 0) {
								if (g_token == INT32_MAX) g_token = 0;
								token = ++g_token;
							}
							live.emplace(xList, Policy::Copy{ Identify(object, xList), token });
							c.listIndex = token;
							c.icon      = icon;
							c.tier      = tier;
							c.quality   = static_cast<std::uint8_t>(ItemInfo::QualityOf(object, xList));
							c.enchanted = ItemInfo::IsEnchanted(object, xList);
							c.favorite  = xList->HasType<RE::ExtraHotkey>();
							const char* name = xList->GetDisplayName(object);
							c.name      = name && *name ? name : BaseName(object);
							add(c, xList->HasType<RE::ExtraWorn>(), xList->HasType<RE::ExtraWornLeft>());
						}
					}
				}

				// the rest of the stack, with nothing on it
				if (count - listed > 0) {
					Candidate c;
					c.formID = object->GetFormID();
					c.count  = count - listed;
					c.name   = BaseName(object);
					c.icon   = icon;
					c.tier      = tier;
					c.enchanted = ItemInfo::IsEnchanted(object, nullptr);
					add(c, false, false);
				}
			}
			g_copies.swap(live);
		}

		class SpellCollector final : public RE::Actor::ForEachSpellVisitor
		{
		public:
			RE::BSContainer::ForEachResult Visit(RE::SpellItem* a_spell) override
			{
				if (a_spell && std::ranges::find(spells, a_spell) == spells.end()) {
					spells.push_back(a_spell);
				}
				return RE::BSContainer::ForEachResult::kContinue;
			}

			std::vector<RE::SpellItem*> spells;
		};

		void AddMagic(RE::PlayerCharacter* a_player, std::array<std::vector<Candidate>, Settings::BOX_COUNT>& a_out)
		{
			RE::TESForm* power = a_player->GetActorRuntimeData().selectedPower;
			RE::TESForm* right = a_player->GetEquippedObject(false);
			RE::TESForm* left  = a_player->GetEquippedObject(true);

			SpellCollector collector;
			a_player->VisitSpells(collector);

			auto*      favourites = RE::MagicFavorites::GetSingleton();
			const auto favourite  = [&](RE::TESForm* a_form) {
				return favourites && std::ranges::find(favourites->spells, a_form) != favourites->spells.end();
			};

			for (auto* spell : collector.spells) {
				Candidate c;
				c.formID = spell->GetFormID();
				c.name   = BaseName(spell);
				c.kind   = Kind::kSpell;
				c.icon   = IconPack::PathFor(spell);
				c.tier   = std::to_underlying(ItemInfo::TierOf(spell));
				c.favorite = favourite(spell);

				switch (spell->GetSpellType()) {
				case RE::MagicSystem::SpellType::kPower:
				case RE::MagicSystem::SpellType::kLesserPower:
				case RE::MagicSystem::SpellType::kVoicePower:
					c.equipped = power == spell;
					a_out[Index(Slot::kPower)].push_back(std::move(c));
					break;
				case RE::MagicSystem::SpellType::kSpell:
					{
						Candidate inRight = c;
						inRight.equipped  = right == spell;
						a_out[Index(Slot::kRightHand)].push_back(std::move(inRight));
						if (!spell->IsTwoHanded()) {
							c.equipped = left == spell;
							a_out[Index(Slot::kLeftHand)].push_back(std::move(c));
						}
					}
					break;
				default:
					break;
				}
			}

			if (auto* data = RE::TESDataHandler::GetSingleton()) {
				for (auto* shout : data->GetFormArray<RE::TESShout>()) {
					if (shout && a_player->HasShout(shout)) {
						Candidate c;
						c.formID   = shout->GetFormID();
						c.name     = BaseName(shout);
						c.kind     = Kind::kShout;
						c.icon     = IconPack::PathFor(shout);
						c.tier     = std::to_underlying(ItemInfo::TierOf(shout));
						c.favorite = favourite(shout);
						c.equipped = power == shout;
						a_out[Index(Slot::kPower)].push_back(std::move(c));
					}
				}
			}
		}

		void Scan(RE::PlayerCharacter* a_player)
		{
			std::array<std::vector<Candidate>, Settings::BOX_COUNT> next;
			AddInventory(a_player, next);
			AddMagic(a_player, next);

			for (auto& list : next) {
				// the guide's order: equipped first, then Mythic down to Common (Unclassified last), then quality VI down to
				// unimproved, then by name
				std::ranges::stable_sort(list, [](const Candidate& a, const Candidate& b) {
					if (a.equipped != b.equipped) {
						return a.equipped;
					}
					const int rankA = ItemInfo::TierRank(static_cast<ItemInfo::Tier>(a.tier));
					const int rankB = ItemInfo::TierRank(static_cast<ItemInfo::Tier>(b.tier));
					if (rankA != rankB) {
						return rankA > rankB;
					}
					if (a.quality != b.quality) {
						return a.quality > b.quality;
					}
					return _stricmp(a.name.c_str(), b.name.c_str()) < 0;
				});
			}
			g_candidates = std::move(next);
		}

		// the live inventory entry for an object, and the copy (extra list) a candidate meant, for the favourite mark
		std::pair<RE::InventoryEntryData*, RE::ExtraDataList*> LiveEntry(RE::PlayerCharacter* a_player, RE::TESBoundObject* a_object,
			const Candidate& a_candidate)
		{
			auto* changes = a_player->GetInventoryChanges();
			if (!changes || !changes->entryList) {
				return { nullptr, nullptr };
			}
			for (auto* entry : *changes->entryList) {
				if (!entry || entry->object != a_object) {
					continue;
				}
				if (a_candidate.listIndex < 0 || !entry->extraLists) {
					return { entry, nullptr };
				}
				for (auto* list : *entry->extraLists) {
					if (list && Existing(a_object, list) == a_candidate.listIndex) return { entry, list };
				}
				return { nullptr, nullptr };
			}
			return { nullptr, nullptr };
		}

		void ToggleFavourite(RE::PlayerCharacter* a_player, RE::TESForm* a_form, const Candidate& a_candidate)
		{
			const bool set = !a_candidate.favorite;
			if (a_candidate.kind != Kind::kItem) {
				auto* favourites = RE::MagicFavorites::GetSingleton();
				if (!favourites) {
					logger::warn("[Favourite] no magic favourites list");
					return;
				}
				if (set) {
					favourites->SetFavorite(a_form);
				} else {
					favourites->RemoveFavorite(a_form);
				}
			} else {
				auto* object  = a_form->As<RE::TESBoundObject>();
				auto* changes = a_player->GetInventoryChanges();
				const auto [entry, xList] = object ? LiveEntry(a_player, object, a_candidate) : std::pair<RE::InventoryEntryData*, RE::ExtraDataList*>{};
				if (!changes || !entry) {
					logger::warn("[Favourite] {} isn't in the inventory's changed items, so it can't be marked", a_candidate.name);
					return;
				}
				if (a_candidate.listIndex >= 0 && !xList) {
					logger::warn("[Favourite] {} is no longer in the inventory as it was", a_candidate.name);
					return;
				}
				if (set) {
					changes->SetFavorite(entry, xList);
				} else {
					changes->RemoveFavorite(entry, xList);
				}
			}
			logger::info("[Favourite] {} {} ({:08X}, copy {})", set ? "marked" : "unmarked", a_candidate.name, a_candidate.formID,
				a_candidate.listIndex);
		}

		void Apply(const Request& a_request)
		{
			auto* player  = RE::PlayerCharacter::GetSingleton();
			auto* manager = RE::ActorEquipManager::GetSingleton();
			auto* form    = RE::TESForm::LookupByID(a_request.candidate.formID);
			if (!player || !manager || !form) {
				logger::warn("[Equip] couldn't find {:08X}", a_request.candidate.formID);
				return;
			}

			// A plain stack may have disappeared while a different, enhanced copy remains.
			if (a_request.candidate.kind == Kind::kItem && a_request.candidate.listIndex < 0) {
				auto* obj = form->As<RE::TESBoundObject>();
				auto inv = player->GetInventory([obj](RE::TESBoundObject& value) { return obj == &value; });
				auto it = inv.find(obj);
				if (it == inv.end() || !it->second.second) return;
				auto remaining = it->second.first;
				if (auto* lists = it->second.second->extraLists) {
					for (auto* list : *lists) if (list) remaining -= std::max(1, list->GetCount());
				}
				if (remaining <= 0) return;
			}
			if (a_request.favorite) {
				ToggleFavourite(player, form, a_request.candidate);
				return;
			}

			const Slot  slot      = SLOTS[a_request.box].slot;
			const auto* leftHand  = EquipSlot(RE::DEFAULT_OBJECTS::kLeftHandEquip);
			const auto* rightHand = EquipSlot(RE::DEFAULT_OBJECTS::kRightHandEquip);
			const auto* hand      = slot == Slot::kLeftHand ? leftHand : slot == Slot::kRightHand ? rightHand : nullptr;
			const char* verb = a_request.unequip ? "unequip" : "equip";

			switch (a_request.candidate.kind) {
			case Kind::kShout:
				if (auto* shout = form->As<RE::TESShout>(); shout && !a_request.unequip) {
					manager->EquipShout(player, shout);
				}
				break;
			case Kind::kSpell:
				if (auto* spell = form->As<RE::SpellItem>()) {
					if (slot == Slot::kPower) {
						if (!a_request.unequip) {
							manager->EquipSpell(player, spell, EquipSlot(RE::DEFAULT_OBJECTS::kVoiceEquip));
						}
					} else if (a_request.unequip) {
						player->DeselectSpell(spell);
					} else {
						manager->EquipSpell(player, spell, spell->IsTwoHanded() ? nullptr : hand);
					}
				}
				break;
			case Kind::kItem:
				if (auto* object = form->As<RE::TESBoundObject>()) {
					RE::ExtraDataList* xList = nullptr;
					if (a_request.candidate.listIndex >= 0) {
						xList = ResolveCopy(object, a_request.candidate.listIndex);
						if (!xList) {
							logger::warn("[Equip] {} is no longer in the inventory as it was", a_request.candidate.name);
							return;
						}
					}
					// checked again here: the page's list may be a frame or two old
					if (player->GetItemCount(object) <= 0) {
						logger::warn("[Equip] {} isn't in the inventory any more", a_request.candidate.name);
						return;
					}
					// weapons go to the box's hand; armour, shields, two-handers and torches to their own slots
					const RE::BGSEquipSlot* equipSlot = form->Is(RE::FormType::Weapon) && !IsTwoHanded(form) ? hand : nullptr;
					const auto quantity = slot == Slot::kAmmo ? player->GetItemCount(object) : 1;
					if (a_request.unequip) {
						manager->UnequipObject(player, object, xList, quantity, equipSlot);
					} else {
						manager->EquipObject(player, object, xList, quantity, equipSlot);
					}
				}
				break;
			}

			logger::info("[Equip] {} {} ({:08X}) in {}", verb, a_request.candidate.name, a_request.candidate.formID, SLOTS[a_request.box].label);
		}
	}

	RE::ExtraDataList* ResolveCopy(RE::TESForm* form, std::int32_t token)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* changes = player ? player->GetInventoryChanges() : nullptr;
		if (token < 0 || !changes || !changes->entryList) return nullptr;
		for (auto* entry : *changes->entryList) {
			if (!entry || entry->object != form || !entry->extraLists) continue;
			for (auto* list : *entry->extraLists) {
				if (list && Existing(form, list) == token) return list;
			}
		}
		return nullptr;
	}

	void RequestScan()
	{
		g_scanDue = true;
	}

	void Refresh()
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) {
			return;
		}

		const auto now = Clock::now();
		if (!g_scanDue.exchange(false) && now < g_nextScan) return;
		g_nextScan = now + std::chrono::milliseconds(750);
		Scan(player);

		auto next = std::make_shared<Snapshot>();
		auto at   = [&](Slot a_slot) -> SlotState& { return (*next)[Index(a_slot)]; };
		auto fill = [](SlotState& a_state, RE::TESForm* a_form) {
			if (a_form) {
				a_state.formID = a_form->GetFormID();
				a_state.name   = BaseName(a_form);
				a_state.icon   = IconPack::PathFor(a_form);
			}
		};

		fill(at(Slot::kPower), player->GetActorRuntimeData().selectedPower);

		RE::TESForm* right = player->GetEquippedObject(false);
		RE::TESForm* left  = player->GetEquippedObject(true);
		fill(at(Slot::kRightHand), right);

		if (!left) {
			left = player->GetWornArmor(BipedSlot::kShield);
		}
		if (left && left == right && IsTwoHanded(right)) {
			at(Slot::kLeftHand).note = "Held in both hands";
		}
		fill(at(Slot::kLeftHand), left);

		RE::TESForm* head = player->GetWornArmor(BipedSlot::kHead);
		if (!head) {
			head = player->GetWornArmor(BipedSlot::kHair);
		}
		if (!head) {
			head = player->GetWornArmor(BipedSlot::kCirclet);
		}
		fill(at(Slot::kHead), head);

		fill(at(Slot::kChest), player->GetWornArmor(BipedSlot::kBody));
		fill(at(Slot::kHands), player->GetWornArmor(BipedSlot::kHands));
		fill(at(Slot::kFeet), player->GetWornArmor(BipedSlot::kFeet));
		fill(at(Slot::kAmulet), player->GetWornArmor(BipedSlot::kAmulet));
		fill(at(Slot::kRing), player->GetWornArmor(BipedSlot::kRing));

		fill(at(Slot::kAmmo), player->GetCurrentAmmo());

		for (std::size_t i = 0; i < Settings::BOX_COUNT; ++i) {
			auto& state      = (*next)[i];
			state.candidates = std::move(g_candidates[i]);
			if (!state.formID) {
				continue;
			}
			// how many: arrows are one stack, maybe split over several copies
			state.count = 0;
			for (const auto& c : state.candidates) {
				if (c.formID == state.formID) {
					state.count += c.count;
				}
			}
			state.count = std::max(1, state.count);
			// the equipped copy's tier and extra list, from the scan; else the base item's
			const auto equipped = std::ranges::find_if(state.candidates,
				[&](const Candidate& a_c) { return a_c.equipped && a_c.formID == state.formID; });
			if (equipped != state.candidates.end()) {
				state.name      = equipped->name;
				state.tier      = equipped->tier;
				state.quality   = equipped->quality;
				state.enchanted = equipped->enchanted;
				state.listIndex = equipped->listIndex;
			} else {
				auto* form      = RE::TESForm::LookupByID(state.formID);
				state.tier      = std::to_underlying(ItemInfo::TierOf(form));
				state.enchanted = ItemInfo::IsEnchanted(form, nullptr);
			}
		}

		std::scoped_lock lock{ g_snapshotLock };
		if (*g_snapshot != *next) g_snapshot = std::move(next);
	}

	std::shared_ptr<const Snapshot> Get()
	{
		std::scoped_lock lock{ g_snapshotLock };
		return g_snapshot;
	}

	void Queue(Request a_request)
	{
		std::scoped_lock lock{ g_requestLock };
		g_requests.push_back(std::move(a_request));
	}

	bool ProcessRequests()
	{
		std::vector<Request> requests;
		{
			std::scoped_lock lock{ g_requestLock };
			requests.swap(g_requests);
		}
		for (const auto& request : requests) {
			Apply(request);
		}
		if (!requests.empty()) {
			g_scanDue = true;
			return true;
		}
		return false;
	}
}
