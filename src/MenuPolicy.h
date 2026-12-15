#pragma once

#include <cstdint>

namespace ECM::Policy
{
	enum class Display { Waiting, Character, Inventory };

	constexpr Display ChooseDisplay(bool rendered, bool input, bool failed, bool expired)
	{
		if (failed) return Display::Inventory;
		if (rendered && input) return Display::Character;
		return expired ? Display::Inventory : Display::Waiting;
	}

	// Compare these fields only after matching a live list address. The address is
	// never sent to the page. Changed tempering or enchantment invalidates the token.
	struct Identity
	{
		std::uint32_t form;
		std::uint32_t owner;
		std::uint16_t uid;
		bool hasUID;
		float health;
		std::uint32_t enchantment;
		bool operator==(const Identity&) const = default;
	};

	struct Copy
	{
		Identity identity;
		std::int32_t token;

		constexpr std::int32_t Match(const Identity& live) const
		{
			return identity == live ? token : -1;
		}
	};

	template <class Thresholds>
	constexpr int Quality(float health, const Thresholds& thresholds)
	{
		int rank = 0;
		for (const float threshold : thresholds) {
			if (health < threshold - 0.001f) break;
			++rank;
		}
		return rank;
	}
}
