#pragma once

#include "Settings.h"

namespace ECM::Equipment
{
	enum class Slot : std::uint32_t
	{
		kPower,
		kRightHand,
		kBow,     // quick-swap: the bow or crossbow last used, ready to take in hand
		kAmmo,
		kDagger,  // quick-swap: the dagger last used
		kLeftHand,
		kHead,
		kChest,
		kHands,
		kFeet,
		kAmulet,
		kRing
	};

	struct SlotInfo
	{
		Slot        slot;
		const char* label;
		bool        leftColumn;
		int         row;  // 0 at the top of its column
	};

	// box order: the left column top to bottom, then the right. the power is the diamond above the left column's boxes
	inline constexpr std::array<SlotInfo, Settings::BOX_COUNT> SLOTS{ {
		{ Slot::kPower,     "Power",      true,  0 },
		{ Slot::kRightHand, "Right Hand", true,  1 },
		{ Slot::kBow,       "Bow",        true,  2 },
		{ Slot::kAmmo,      "Ammo",       true,  3 },
		{ Slot::kDagger,    "Dagger",     true,  4 },
		{ Slot::kLeftHand,  "Left Hand",  true,  5 },
		{ Slot::kHead,      "Head",       false, 0 },
		{ Slot::kChest,     "Chest",      false, 1 },
		{ Slot::kHands,     "Hands",      false, 2 },
		{ Slot::kFeet,      "Feet",       false, 3 },
		{ Slot::kAmulet,    "Amulet",     false, 4 },
		{ Slot::kRing,      "Ring",       false, 5 },
	} };

	inline constexpr int ROWS = 6;

	// a quick-swap box keeps a weapon that isn't necessarily in hand; clicking it takes that weapon in hand
	[[nodiscard]] constexpr bool IsQuickSwap(Slot a_slot) { return a_slot == Slot::kBow || a_slot == Slot::kDagger; }

	enum class Kind : std::uint8_t
	{
		kItem,   // something in the inventory
		kSpell,  // a known spell or power
		kShout
	};

	// one thing that can go in a slot: an inventory stack (or one tempered/enchanted copy of it), a spell, a power or a shout
	struct Candidate
	{
		RE::FormID   formID    = 0;
		std::string  name;
		std::int32_t count     = 1;
		std::int32_t listIndex = -1;  // which of the inventory entry's extra lists, -1 for the plain stack
		Kind         kind      = Kind::kItem;
		bool         equipped  = false;
		std::string  icon;                // its picture's key (see Icons.h), empty for none
		std::uint8_t tier      = 0;       // ItemInfo::Tier, the tile's colour
		bool         favorite  = false;   // in the game's favourites
	};

	struct SlotState
	{
		std::string            name;               // what's equipped, empty for nothing
		RE::FormID             formID    = 0;
		std::string            icon;               // the equipped item's picture key (see Icons.h)
		std::uint8_t           tier      = 0;      // ItemInfo::Tier of the equipped item
		std::int32_t           listIndex = -1;     // the equipped copy's extra list, for its card
		bool                   available = true;   // false for a slot the game doesn't have
		bool                   inHand    = true;   // a quick-swap box's weapon is held right now
		std::int32_t           count     = 1;      // how many of it there are, e.g. arrows
		std::string            note;               // why it's unavailable, or extra detail for the tooltip
		std::vector<Candidate> candidates;         // everything that can go in this slot, equipped first

		[[nodiscard]] std::size_t Others() const
		{
			return static_cast<std::size_t>(std::ranges::count_if(candidates, [](const Candidate& a_c) { return !a_c.equipped; }));
		}
	};

	using Snapshot = std::array<SlotState, Settings::BOX_COUNT>;

	// reads what the player has equipped each call, and everything they could equip every so often or when asked.
	// main thread only
	void Refresh();

	// rescans the inventory on the next Refresh(). any thread
	void RequestScan();

	// the last Refresh(), for drawing on the render thread. cheap to call
	[[nodiscard]] std::shared_ptr<const Snapshot> Get();

	struct Request
	{
		std::size_t box = 0;
		Candidate   candidate;
		bool        unequip  = false;
		bool        favorite = false;  // toggle the favourite mark instead of equipping
	};

	// asks for an equip or unequip from any thread. it's carried out on the main thread by ProcessRequests()
	void Queue(Request a_request);

	// carries out the queued requests. main thread only. returns whether anything was done
	bool ProcessRequests();

	// the quick-swap boxes' weapons are kept in the save (SKSE co-save). at plugin load
	void RegisterSerialization();
}
