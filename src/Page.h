#pragma once

// The character screen's page: one fullscreen Magelight view over the inventory, at
// Data/Magelight/EnhancedCharacterMenu/views/screen/index.html. The page draws the boxes, the hover grid and the item card;
// this side sends it what's equipped and carries out what it asks.
//
// To the page (InteropCall, read with magelight.on):
//   ecm_state  {"layout":{..., "rows"}, "player":{name, race, level, xp (0-1), armor, health, magicka, stamina, weight, weightMax, gold},
//              "boxes":[{box, slot label, left, row, spare, available, note, name, formID, listIndex, count, tier, quality, enchanted,
//              icon, items:[{formID, listIndex, name, count, kind, equipped, favorite, tier, quality, enchanted, icon}]}]}   whenever it changes
//   ecm_card   an item's card, see ItemInfo::CardJson                                       when asked
// From the page (magelight.send('ecm_send', "<command> <args>")):
//   frame                        once per animation frame, so the main-thread work runs while the page holds the input
//   equip <box> <formID> <list>  / unequip <box> <formID> <list> / favorite <box> <formID> <list> (toggles it)
//   rendered <session>          confirms first successful render before requesting input
//   card <formID> <list>
//   menu <map|skills|magic|journal|inventory|settings>   the header's tabs
//   zoom <+1|-1>, close, ready
//
// While the page shows, it holds Magelight's UI mode: the cursor and keys go to it. Escape leaves UI mode, which closes
// the inventory. Other plugins still read polled keys (kUIModeFlagPassPolledKeys), so the toggle key and FLICK work.
namespace ECM::Page
{
	inline constexpr const char* MOD_ID = "EnhancedCharacterMenu";

	// registers with Magelight and creates the view. at kDataLoaded
	void Register();

	[[nodiscard]] bool Available();  // Magelight is there and the view exists
	[[nodiscard]] bool Ready();
	[[nodiscard]] bool IsOpen();     // shown and asked for UI mode

	// main thread
	void Open();
	void Close();
	void Tick();  // sends the state when it changed

	struct Status
	{
		std::string host;      // Magelight's version, or why there's none
		bool        domReady = false;
		bool        uiMode   = false;
		std::string lastError;
	};
	[[nodiscard]] Status GetStatus();
}
