#include "CharacterScreen.h"

#include "CameraOverride.h"
#include "Equipment.h"
#include "IconPack.h"
#include "Page.h"
#include "Settings.h"

namespace ECM
{
	namespace
	{
		// the inventory's per-frame update, which runs while the game's paused. Show Player In Inventory drives its camera
		// from the same place, so ours ticks at the same point in the frame. vtable hooks chain, so both run
		struct AdvanceMovieHook
		{
			static void thunk(RE::InventoryMenu* a_this, float a_interval, std::uint32_t a_currentTime)
			{
				func(a_this, a_interval, a_currentTime);
				CharacterScreen::GetSingleton()->Update(a_this, a_interval);
			}

			static inline REL::Relocation<decltype(thunk)> func;

			static void Install()
			{
				REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_InventoryMenu[0] };
				func = vtbl.write_vfunc(0x5, thunk);
				logger::info("Hooked InventoryMenu::AdvanceMovie");
			}
		};

		// SkyUI's lists, then the game's own, then the engine's item list clip as a last resort
		constexpr std::array<const char*, 2> LIST_PATHS{ "_root.Menu_mc.inventoryLists", "_root.Menu_mc.InventoryLists_mc" };

		// SkyUI's bottom bar, then the game's own
		constexpr std::array<const char*, 2> BAR_PATHS{ "_root.Menu_mc.bottomBar", "_root.Menu_mc.BottomBar_mc" };
	}

	void CharacterScreen::Install()
	{
		if (auto* ui = RE::UI::GetSingleton()) {
			ui->AddEventSink<RE::MenuOpenCloseEvent>(this);
			logger::info("Listening for menu events");
		}
		AdvanceMovieHook::Install();
	}

	bool CharacterScreen::BoxesVisible() const
	{
		return Settings::values.enabled && inventoryOpen.load() && showing.load();
	}

	RE::BSEventNotifyControl CharacterScreen::ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*)
	{
		if (a_event && a_event->menuName == RE::InventoryMenu::MENU_NAME) {
			if (a_event->opening) {
				OnOpen();
			} else {
				OnClose();
			}
		}
		return RE::BSEventNotifyControl::kContinue;
	}

	void CharacterScreen::OnOpen()
	{
		listHidden        = false;
		barHidden         = false;
		itemDisplayHidden = false;
		loggedListMissing = false;
		showing           = Settings::values.openOnCharacter;
		inventoryOpen     = true;
		static std::once_flag icons;
		std::call_once(icons, IconPack::Rescan);
		Equipment::RequestScan();
		rescanFrames = 0;
		lastUpdate   = {};

		const bool spii = GetModuleHandleW(L"ShowPlayerInInventory.dll") != nullptr;
		logger::info("Inventory opened: enabled={} showing={} centreCamera={} ShowPlayerInInventory.dll {}",
			Settings::values.enabled, showing.load(), Settings::values.centreCamera, spii ? "loaded" : "NOT loaded");
	}

	void CharacterScreen::OnClose()
	{
		inventoryOpen = false;
		Page::Close();
		CameraOverride::GetSingleton()->Reset();
		SetItemDisplayHidden(false);
		listHidden = false;  // the menu and its movie are gone
		barHidden  = false;

		if (settingsDirty) {
			settingsDirty = false;
			Settings::Save();
		}
		logger::info("Inventory closed, everything handed back");
	}

	void CharacterScreen::RestoreInventory()
	{
		// Render failure can stop both page frames and AdvanceMovie. Restore immediately.
		if (!inventoryOpen.load()) return;
		showing = false;
		Page::Close();
		if (auto* ui = RE::UI::GetSingleton()) {
			if (const auto menu = ui->GetMenu<RE::InventoryMenu>()) {
				if (listHidden) SetListHidden(menu.get(), false);
				if (barHidden) SetBottomBarHidden(menu.get(), false);
			}
		}
		SetItemDisplayHidden(false);
		CameraOverride::GetSingleton()->Reset();
	}

	void CharacterScreen::Toggle()
	{
		if (!inventoryOpen.load()) {
			return;
		}
		showing = !showing.load();
		Equipment::RequestScan();
		logger::info("Toggled to the {}", showing.load() ? "character screen" : "item list");
	}

	void CharacterScreen::Zoom(int a_direction)
	{
		auto& zoom = Settings::values.zoom;
		zoom       = std::clamp(zoom + Settings::ZOOM_STEP * static_cast<float>(a_direction), Settings::ZOOM_MIN, Settings::ZOOM_MAX);
		settingsDirty = true;
		CameraOverride::GetSingleton()->RequestFraming();
	}

	void CharacterScreen::Update(RE::InventoryMenu* a_menu, float a_interval)
	{
		if (!inventoryOpen.load()) {
			return;
		}

		// once a frame, from whichever caller comes first
		const auto now = std::chrono::steady_clock::now();
		if (lastUpdate != std::chrono::steady_clock::time_point{} && now - lastUpdate < std::chrono::milliseconds(4)) {
			return;
		}
		if (a_interval <= 0.0f) {
			a_interval = lastUpdate == std::chrono::steady_clock::time_point{} ? 1.0f / 60.0f :
			                                                                     std::min(0.1f, std::chrono::duration<float>(now - lastUpdate).count());
		}
		lastUpdate = now;

		RE::GPtr<RE::InventoryMenu> held;
		if (!a_menu) {
			if (auto* ui = RE::UI::GetSingleton()) {
				held   = ui->GetMenu<RE::InventoryMenu>();
				a_menu = held.get();
			}
		}
		if (!a_menu) {
			return;
		}

		ApplyPendingEquips();
		if (rescanFrames.load() > 0) {
			--rescanFrames;
			Equipment::RequestScan();
		}
		if (BoxesVisible()) {
			Equipment::Refresh();
			if (!Page::IsOpen()) Page::Open();
			Page::Tick();
			if (!Page::IsOpen()) showing = false;
		} else if (Page::IsOpen()) {
			Page::Close();
		}
		const bool active = BoxesVisible() && Page::Ready();

		// hidden every frame while showing, as a list can show itself again on a category change. shown once on the way back
		if (active || listHidden) {
			SetListHidden(a_menu, active);
		}
		if (active || barHidden) {
			SetBottomBarHidden(a_menu, active);
		}
		if (active != itemDisplayHidden) {
			SetItemDisplayHidden(active);
		}

		CameraOverride::GetSingleton()->Tick(active && Settings::values.centreCamera, a_interval);
	}

	void CharacterScreen::SetListHidden(RE::InventoryMenu* a_menu, bool a_hidden)
	{
		auto* movie = a_menu->uiMovie.get();
		if (!movie) {
			return;
		}

		RE::GFxValue clip;
		const char*  found = nullptr;
		for (const char* path : LIST_PATHS) {
			if (movie->GetVariable(&clip, path) && clip.IsDisplayObject()) {
				found = path;
				break;
			}
		}
		if (!found) {
			if (auto* itemList = a_menu->GetRuntimeData().itemList; itemList && itemList->root.IsDisplayObject()) {
				clip  = itemList->root;
				found = "itemList->root";
			}
		}

		if (!found) {
			if (!loggedListMissing) {
				loggedListMissing = true;
				logger::warn("Couldn't find the inventory's item list to hide. An unusual UI mod?");
			}
			listPath = "not found";
			return;
		}

		if (listPath.load() != found) {
			listPath = found;
		}
		clip.SetMember("_visible", RE::GFxValue(!a_hidden));

		if (listHidden != a_hidden) {
			listHidden = a_hidden;
			logger::info("Item list {} ({})", a_hidden ? "hidden" : "shown", found);
		}
	}

	void CharacterScreen::SetBottomBarHidden(RE::InventoryMenu* a_menu, bool a_hidden)
	{
		auto* movie = a_menu->uiMovie.get();
		if (!movie) {
			return;
		}
		const char* found = nullptr;
		for (const char* path : BAR_PATHS) {
			RE::GFxValue clip;
			if (movie->GetVariable(&clip, path) && clip.IsDisplayObject()) {
				clip.SetMember("_visible", RE::GFxValue(!a_hidden));
				found = path;
				break;
			}
		}
		if (barHidden != a_hidden) {
			barHidden = a_hidden;
			logger::info("Bottom bar {} ({})", a_hidden ? "hidden" : "shown", found ? found : "not found");
		}
	}

	void CharacterScreen::ApplyPendingEquips()
	{
		if (!Equipment::ProcessRequests()) {
			return;
		}

		// the hidden item list is told, so it's right when switched back to
		if (inventoryOpen.load()) {
			if (auto* ui = RE::UI::GetSingleton()) {
				if (const auto menu = ui->GetMenu<RE::InventoryMenu>()) {
					if (auto* itemList = menu->GetRuntimeData().itemList) {
						itemList->Update(RE::PlayerCharacter::GetSingleton());
					}
				}
			}
		}

		// queued equips land over the next frame or two, and the movie may be paused, so rescan now and on the next few
		// frame ticks
		Equipment::RequestScan();
		Equipment::Refresh();
		rescanFrames = 3;
	}

	void CharacterScreen::SetItemDisplayHidden(bool a_hidden)
	{
		if (itemDisplayHidden == a_hidden) {
			return;
		}
		itemDisplayHidden = a_hidden;
		// through FLICK, which holds one ask per plugin beside Show Player In Inventory's own setting
		FUCK::SetItemDisplayHidden(a_hidden, a_hidden);
	}
}
