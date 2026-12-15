#pragma once

namespace ECM
{
	// The character screen's state while the inventory is open: whether it's showing (or the item list is), hiding the list,
	// keeping the item preview and card out of the way, asking for the centred camera, and opening the page (Page.h).
	//
	// Engine work happens in Update() on the main thread, called from the InventoryMenu's AdvanceMovie and, as that may stop
	// while the page holds the input, from the page's own frame message. Whichever comes first in a frame does the work.
	class CharacterScreen final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
	{
	public:
		static CharacterScreen* GetSingleton()
		{
			static CharacterScreen singleton;
			return &singleton;
		}

		// the menu event sink and the AdvanceMovie hook. at kDataLoaded
		void Install();

		[[nodiscard]] bool InventoryOpen() const { return inventoryOpen.load(); }
		[[nodiscard]] bool Showing() const { return showing.load(); }
		[[nodiscard]] bool BoxesVisible() const;
		[[nodiscard]] const char* ListPath() const { return listPath.load(); }

		// main thread
		void Toggle();
		void RestoreInventory();
		void Zoom(int a_direction);
		// the frame's work. a_menu may be null (looked up then); a_interval 0 measures it
		void Update(RE::InventoryMenu* a_menu, float a_interval);

		// carries out queued equips, tells the hidden item list, and refreshes the boxes over the next few frames as the
		// equips land
		void ApplyPendingEquips();

		RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override;

	private:
		CharacterScreen() = default;

		void OnOpen();
		void OnClose();
		void SetListHidden(RE::InventoryMenu* a_menu, bool a_hidden);
		void SetBottomBarHidden(RE::InventoryMenu* a_menu, bool a_hidden);
		void SetItemDisplayHidden(bool a_hidden);

		std::atomic_bool         inventoryOpen{ false };
		std::atomic_bool         showing{ false };
		std::atomic<const char*> listPath{ "not looked for yet" };
		std::atomic_int          rescanFrames{ 0 };

		// main thread only
		bool listHidden        = false;
		bool barHidden         = false;  // the menu's own bottom bar (armour, weight, gold), under the page's footer
		bool itemDisplayHidden = false;
		bool settingsDirty     = false;
		bool loggedListMissing = false;

		std::chrono::steady_clock::time_point lastUpdate{};
	};
}
