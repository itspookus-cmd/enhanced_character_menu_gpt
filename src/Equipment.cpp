#include "Equipment.h"

#include "IconPack.h"
#include "ItemInfo.h"

// windows.h renames GetObject to GetObjectA, which hides BGSDefaultObjectManager::GetObject
#undef GetObject

namespace ECM::Equipment
{
	namespace
	{
		using BipedSlot = RE::BGSBipedObjectForm::BipedObjectSlot;

		// how often the inventory is rescanned while the menu's open, in frames, besides after every equip
		constexpr std::uint32_t RESCAN_FRAMES = 30;

		std::mutex                      g_snapshotLock;
		std::shared_ptr<const Snapshot> g_snapshot = std::make_shared<Snapshot>();

		// main thread only
		std::array<std::vector<Candidate>, Settings::BOX_COUNT> g_candidates;
		std::uint32_t                                           g_framesSinceScan = 0;
		std::atomic_bool                                        g_scanDue{ true };

		std::mutex           g_requestLock;
		std::vector<Request> g_requests;

		// the quick-swap boxes' weapons: the last bow and dagger used, kept in the co-save. main thread only
		struct Remembered
		{
			RE::FormID  formID = 0;
			std::string name;  // which copy: a tempered or enchanted one has its own name
		};
		std::array<Remembered, 2> g_remembered;  // bow, dagger

		Remembered& Memory(Slot a_slot) { return g_remembered[a_slot == Slot::kBow ? 0 : 1]; }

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

		bool IsBowLike(const RE::TESForm* a_form)
		{
			const auto* weapon = a_form ? a_form->As<RE::TESObjectWEAP>() : nullptr;
			return weapon && (weapon->IsBow() || weapon->IsCrossbow());
		}

		bool IsDagger(const RE::TESForm* a_form)
		{
			const auto* weapon = a_form ? a_form->As<RE::TESObjectWEAP>() : nullptr;
			return weapon && weapon->GetWeaponType() == RE::WEAPON_TYPE::kOneHandDagger;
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
				if (IsBowLike(weapon)) {
					return { Slot::kRightHand, Slot::kBow };
				}
				if (IsTwoHanded(weapon)) {
					return { Slot::kRightHand };
				}
				if (IsDagger(weapon)) {
					return { Slot::kRightHand, Slot::kLeftHand, Slot::kDagger };
				}
				return { Slot::kRightHand, Slot::kLeftHand };
			}
			if (auto* ammo = a_object->As<RE::TESAmmo>()) {
				if (ammo->GetPlayable()) {
					return { Slot::kAmmo };
				}
				return {};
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
			auto inventory = a_player->GetInventory([](RE::TESBoundObject& a_object) {
				return a_object.Is(RE::FormType::Armor) || a_object.Is(RE::FormType::Weapon) || a_object.Is(RE::FormType::Light) ||
				       a_object.Is(RE::FormType::Ammo);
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

				auto add = [&](const Candidate& a_base, bool a_wornRight, bool a_wornLeft) {
					for (const Slot slot : targets) {
						Candidate c = a_base;
						switch (slot) {
						case Slot::kRightHand: c.equipped = a_wornRight; break;
						case Slot::kLeftHand:  c.equipped = a_wornLeft || (a_wornRight && !object->Is(RE::FormType::Weapon)); break;
						default:               c.equipped = a_wornRight || a_wornLeft; break;
						}
						a_out[Index(slot)].push_back(std::move(c));
					}
				};

				// each extra list is a distinct copy: tempered, enchanted, renamed, or worn
				std::int32_t listed = 0;
				std::int32_t index  = 0;
				if (entry->extraLists) {
					for (auto* xList : *entry->extraLists) {
						if (xList) {
							const std::int32_t n = std::max(1, xList->GetCount());
							listed += n;

							Candidate c;
							c.formID    = object->GetFormID();
							c.count     = n;
							c.listIndex = index;
							c.icon      = icon;
							c.tier      = std::to_underlying(ItemInfo::TierOf(object, xList));
							c.favorite  = xList->HasType<RE::ExtraHotkey>();
							const char* name = xList->GetDisplayName(object);
							c.name      = name && *name ? name : BaseName(object);
							add(c, xList->HasType<RE::ExtraWorn>(), xList->HasType<RE::ExtraWornLeft>());
						}
						++index;
					}
				}

				// the rest of the stack, with nothing on it
				if (count - listed > 0) {
					Candidate c;
					c.formID = object->GetFormID();
					c.count  = count - listed;
					c.name   = BaseName(object);
					c.icon   = icon;
					c.tier   = std::to_underlying(ItemInfo::TierOf(object));
					add(c, false, false);
				}
			}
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

			// the ammo the game has nocked: its stack may carry no worn mark
			if (auto* ammo = a_player->GetCurrentAmmo()) {
				auto& list = next[Index(Slot::kAmmo)];
				if (std::ranges::none_of(list, [](const Candidate& a_c) { return a_c.equipped; })) {
					for (auto& c : list) {
						if (c.formID == ammo->GetFormID()) {
							c.equipped = true;
						}
					}
				}
			}

			for (auto& list : next) {
				std::ranges::stable_sort(list, [](const Candidate& a, const Candidate& b) {
					if (a.equipped != b.equipped) {
						return a.equipped;
					}
					if (a.kind != b.kind) {
						return a.kind < b.kind;
					}
					return a.name < b.name;
				});
			}
			g_candidates = std::move(next);
		}

		// the extra list a candidate meant when it was scanned. the inventory may have changed since, so it's checked by name
		RE::ExtraDataList* FindList(RE::PlayerCharacter* a_player, RE::TESBoundObject* a_object, const Candidate& a_candidate)
		{
			auto inventory = a_player->GetInventory([&](RE::TESBoundObject& a_obj) { return &a_obj == a_object; });
			const auto it  = inventory.find(a_object);
			if (it == inventory.end() || !it->second.second || !it->second.second->extraLists) {
				return nullptr;
			}

			RE::ExtraDataList* byName = nullptr;
			std::int32_t       index  = 0;
			for (auto* xList : *it->second.second->extraLists) {
				if (xList) {
					const char* name    = xList->GetDisplayName(a_object);
					const bool  matches = name && a_candidate.name == name;
					if (index == a_candidate.listIndex && matches) {
						return xList;
					}
					if (matches && !byName) {
						byName = xList;
					}
				}
				++index;
			}
			return byName;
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
				RE::ExtraDataList* byName = nullptr;
				std::int32_t       index  = 0;
				for (auto* xList : *entry->extraLists) {
					if (xList) {
						const char* name    = xList->GetDisplayName(a_object);
						const bool  matches = name && a_candidate.name == name;
						if (index == a_candidate.listIndex && matches) {
							return { entry, xList };
						}
						if (matches && !byName) {
							byName = xList;
						}
					}
					++index;
				}
				return { entry, byName };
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

			if (a_request.favorite) {
				ToggleFavourite(player, form, a_request.candidate);
				return;
			}

			const Slot  slot      = SLOTS[a_request.box].slot;
			const auto* leftHand  = EquipSlot(RE::DEFAULT_OBJECTS::kLeftHandEquip);
			const auto* rightHand = EquipSlot(RE::DEFAULT_OBJECTS::kRightHandEquip);
			const auto* hand      = slot == Slot::kLeftHand ? leftHand :
			                        slot == Slot::kRightHand || slot == Slot::kDagger ? rightHand :
			                                                                              nullptr;
			if (slot == Slot::kDagger && a_request.unequip) {
				// the dagger comes out of whichever hand holds it
				auto* left = player->GetEquippedObject(true);
				hand       = left && left->GetFormID() == a_request.candidate.formID ? leftHand : rightHand;
			}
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
						xList = FindList(player, object, a_request.candidate);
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
					// weapons go to the box's hand; armour, shields, two-handers, torches and ammo to their own slots.
					// a whole stack of arrows is nocked at once
					const RE::BGSEquipSlot* equipSlot = form->Is(RE::FormType::Weapon) && !IsTwoHanded(form) ? hand : nullptr;
					const std::int32_t      count     = form->Is(RE::FormType::Ammo) ? std::max(1, a_request.candidate.count) : 1;
					if (a_request.unequip) {
						manager->UnequipObject(player, object, xList, count, equipSlot);
					} else {
						manager->EquipObject(player, object, xList, count, equipSlot);
						if (IsQuickSwap(slot)) {
							Memory(slot) = { a_request.candidate.formID, a_request.candidate.name };
						}
					}
				}
				break;
			}

			logger::info("[Equip] {} {} ({:08X}) in {}", verb, a_request.candidate.name, a_request.candidate.formID, SLOTS[a_request.box].label);
		}

		// ---- the co-save: the quick-swap boxes' weapons

		constexpr std::uint32_t SERIAL_ID      = 0x45434D4E;  // ECMN
		constexpr std::uint32_t RECORD_QUICK   = 0x51535750;  // QSWP
		constexpr std::uint32_t RECORD_VERSION = 1;
		constexpr std::uint32_t MAX_NAME       = 512;

		void OnSave(SKSE::SerializationInterface* a_intfc)
		{
			if (!a_intfc->OpenRecord(RECORD_QUICK, RECORD_VERSION)) {
				logger::warn("[Save] couldn't write the quick-swap weapons");
				return;
			}
			for (const auto& memory : g_remembered) {
				const std::uint32_t length = static_cast<std::uint32_t>(std::min<std::size_t>(memory.name.size(), MAX_NAME));
				a_intfc->WriteRecordData(memory.formID);
				a_intfc->WriteRecordData(length);
				if (length) {
					a_intfc->WriteRecordData(memory.name.data(), length);
				}
			}
		}

		void OnRevert(SKSE::SerializationInterface*)
		{
			g_remembered = {};
		}

		void OnLoad(SKSE::SerializationInterface* a_intfc)
		{
			g_remembered = {};
			std::uint32_t type = 0, version = 0, length = 0;
			while (a_intfc->GetNextRecordInfo(type, version, length)) {
				if (type != RECORD_QUICK || version != RECORD_VERSION) {
					continue;
				}
				for (auto& memory : g_remembered) {
					RE::FormID    saved = 0;
					std::uint32_t size  = 0;
					if (a_intfc->ReadRecordData(saved) != sizeof(saved) || a_intfc->ReadRecordData(size) != sizeof(size) || size > MAX_NAME) {
						logger::warn("[Load] the quick-swap weapons in this save are damaged");
						g_remembered = {};
						return;
					}
					std::string name(size, '\0');
					if (size && a_intfc->ReadRecordData(name.data(), size) != size) {
						g_remembered = {};
						return;
					}
					RE::FormID resolved = 0;
					if (saved && a_intfc->ResolveFormID(saved, resolved)) {
						memory = { resolved, std::move(name) };
					}
				}
				logger::info("[Load] quick-swap: bow {:08X} \"{}\", dagger {:08X} \"{}\"", g_remembered[0].formID, g_remembered[0].name,
					g_remembered[1].formID, g_remembered[1].name);
			}
		}
	}

	void RegisterSerialization()
	{
		auto* intfc = SKSE::GetSerializationInterface();
		if (!intfc) {
			logger::warn("No SKSE co-save: the bow and dagger boxes won't be remembered between sessions");
			return;
		}
		intfc->SetUniqueID(SERIAL_ID);
		intfc->SetSaveCallback(&OnSave);
		intfc->SetLoadCallback(&OnLoad);
		intfc->SetRevertCallback(&OnRevert);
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

		if (g_scanDue.exchange(false) || ++g_framesSinceScan >= RESCAN_FRAMES) {
			g_framesSinceScan = 0;
			Scan(player);
		}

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

		// a quick-swap box: the weapon of its kind in hand, which it then remembers, else the one it remembers if still carried
		auto quick = [&](Slot a_slot, RE::TESForm* a_held) {
			auto&       state  = at(a_slot);
			auto&       memory = Memory(a_slot);
			const auto& list   = g_candidates[Index(a_slot)];
			if (a_held) {
				fill(state, a_held);
				state.inHand = true;
				const auto copy = std::ranges::find_if(list, [&](const Candidate& a_c) { return a_c.equipped && a_c.formID == a_held->GetFormID(); });
				memory = { a_held->GetFormID(), copy != list.end() ? copy->name : state.name };
				return;
			}
			state.inHand = false;
			if (!memory.formID) {
				return;
			}
			auto copy = std::ranges::find_if(list, [&](const Candidate& a_c) { return a_c.formID == memory.formID && a_c.name == memory.name; });
			if (copy == list.end()) {
				copy = std::ranges::find_if(list, [&](const Candidate& a_c) { return a_c.formID == memory.formID; });
			}
			if (copy == list.end()) {
				return;  // not carried any more; remembered in case it comes back
			}
			state.formID    = copy->formID;
			state.name      = copy->name;
			state.icon      = copy->icon;
			state.tier      = copy->tier;
			state.listIndex = copy->listIndex;
		};
		quick(Slot::kBow, IsBowLike(right) ? right : nullptr);
		quick(Slot::kDagger, IsDagger(right) ? right : (IsDagger(left) ? left : nullptr));

		fill(at(Slot::kAmmo), player->GetCurrentAmmo());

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

		for (std::size_t i = 0; i < Settings::BOX_COUNT; ++i) {
			auto& state      = (*next)[i];
			state.candidates = g_candidates[i];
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
			if (IsQuickSwap(SLOTS[i].slot) && !state.inHand) {
				continue;  // its copy came from the scan already
			}
			// the equipped copy's tier and extra list, from the scan; else the base item's
			const auto equipped = std::ranges::find_if(state.candidates,
				[&](const Candidate& a_c) { return a_c.equipped && a_c.formID == state.formID; });
			if (equipped != state.candidates.end()) {
				state.tier      = equipped->tier;
				state.listIndex = equipped->listIndex;
			} else {
				state.tier = std::to_underlying(ItemInfo::TierOf(RE::TESForm::LookupByID(state.formID)));
			}
		}

		std::scoped_lock lock{ g_snapshotLock };
		g_snapshot = std::move(next);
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
