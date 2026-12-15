#include "../src/MenuPolicy.h"
#include <array>
#include <cassert>

int main()
{
	using namespace ECM::Policy;
	for (int flags = 0; flags < 16; ++flags) {
		const bool painted = flags & 1, input = flags & 2, error = flags & 4, late = flags & 8;
		const auto result = ChooseDisplay(painted, input, error, late);
		assert((result == Display::Character) == (painted && input && !error));
		if (error || (late && !(painted && input))) assert(result == Display::Inventory);
		if (!error && !late && !(painted && input)) assert(result == Display::Waiting);
	}
	const Copy original{ { 100, 200, 3, true, 1.3f, 50 }, 42 };
	assert(original.Match(original.identity) == 42);
	auto changed = original.identity;
	++changed.uid;
	assert(original.Match(changed) == -1);
	changed = original.identity;
	changed.health = 1.6f;
	assert(original.Match(changed) == -1);
	changed = original.identity;
	++changed.enchantment;
	assert(original.Match(changed) == -1);
	constexpr std::array thresholds{ 1.1f, 1.2f, 1.3f, 1.4f, 1.5f, 1.6f };
	assert(Quality(1.0f, thresholds) == 0);
	for (int i = 0; i < 6; ++i) {
		assert(Quality(thresholds[i], thresholds) == i + 1);
		assert(Quality(thresholds[i] - 0.002f, thresholds) == i);
	}
	assert(Quality(5.0f, thresholds) == 6);
}
