#include "SettingsUI.h"

#include "CameraOverride.h"
#include "CharacterScreen.h"
#include "Equipment.h"
#include "IconPack.h"
#include "Page.h"
#include "Settings.h"

namespace ECM::SettingsUI
{
	namespace
	{
		bool Check(const char* a_label, bool& a_value, const char* a_help)
		{
			const bool changed = FUCK::Checkbox(a_label, &a_value);
			FUCK::SetTooltip(a_help);
			if (changed) {
				Settings::Save();
			}
			return changed;
		}

		bool Slider(const char* a_label, float& a_value, float a_min, float a_max, const char* a_format, const char* a_help)
		{
			const bool changed = FUCK::SliderFloat(a_label, &a_value, a_min, a_max, a_format);
			FUCK::SetTooltip(a_help);
			if (FUCK::IsItemDeactivatedAfterEdit()) {
				Settings::Save();
			}
			return changed;
		}

		void DrawGeneral()
		{
			auto& v = Settings::values;
			FUCK::SeparatorText("General");
			Check("Enable", v.enabled, "Turns the character screen on or off.");
			Check("Open on the character screen", v.openOnCharacter,
				"The inventory opens on the character screen. Off: it opens on the item list, and the hotkey switches over.");
			FUCK::DrawManagedHotkey("Switch screen / item list", Settings::toggleKey);
			FUCK::SetTooltip("Switches between the character screen and the item list while the inventory is open.");
		}

		void DrawCamera()
		{
			auto& v      = Settings::values;
			auto* camera = CameraOverride::GetSingleton();
			FUCK::SeparatorText("Camera");
			if (Check("Centre the character", v.centreCamera,
					"Frames the whole body dead centre while the character screen shows, taking over from Show Player In Inventory's "
					"camera and handing it back after.")) {
				camera->RequestFraming();
			}
			FUCK::BeginDisabled(!v.centreCamera);
			if (Slider("Zoom", v.zoom, Settings::ZOOM_MIN, Settings::ZOOM_MAX, "%.2f",
					"How much of the screen's height the character fills. The whole body stays in view at any setting.")) {
				camera->RequestFraming();
			}
			if (Slider("Horizontal position", v.cameraX, -1.0f, 1.0f, "%.2f", "Where the character stands across the screen. 0 is dead centre.")) {
				camera->RequestFraming();
			}
			if (Slider("Vertical position", v.cameraY, -1.0f, 1.0f, "%.2f", "Where the character stands up the screen. 0 is dead centre.")) {
				camera->RequestFraming();
			}
			Check("Mouse wheel zooms", v.wheelZoom, "The mouse wheel zooms in and out while the character screen shows.");
			if (FUCK::Button("Reset camera")) {
				Settings::ResetCamera();
				camera->RequestFraming();
			}
			FUCK::EndDisabled();
		}

		void DrawLayout()
		{
			auto& v = Settings::values;
			FUCK::SeparatorText("Boxes");
			Slider("Box size", v.boxSize, 24.0f, 200.0f, "%.0f", "Each box's width and height, on a 1280x720 screen. Scales with your resolution.");
			Slider("Gap between boxes", v.boxGap, 0.0f, 120.0f, "%.0f", "Space between boxes in a column.");
			Slider("Left column", v.leftColumnX, -640.0f, 0.0f, "%.0f", "How far left of the centre the weapons column sits.");
			Slider("Right column", v.rightColumnX, 0.0f, 640.0f, "%.0f", "How far right of the centre the armour column sits.");
			Slider("Columns up/down", v.columnY, -300.0f, 300.0f, "%.0f", "Moves both columns up (negative) or down (positive).");
			Slider("Box opacity", v.boxOpacity, 0.0f, 1.0f, "%.2f", "How dark the empty boxes are.");
			Check("Show slot names", v.showLabels, "Shows each slot's name inside its box.");
			Check("Show item counts", v.showCounts, "A small number on each box: how many other things you could put in that slot.");

			FUCK::SeparatorText("Grid");
			FUCK::SliderInt("Grid columns", &v.gridColumns, 1, 10);
			FUCK::SetTooltip("How many items across the hover grid shows.");
			if (FUCK::IsItemDeactivatedAfterEdit()) {
				Settings::Save();
			}
			FUCK::SliderInt("Grid rows", &v.gridRows, 1, 10);
			FUCK::SetTooltip("How many rows show before the grid scrolls. Scroll with the mouse wheel over it.");
			if (FUCK::IsItemDeactivatedAfterEdit()) {
				Settings::Save();
			}
			Slider("Grid cell size", v.gridCellScale, 0.4f, 2.0f, "%.2f", "A grid cell's size against a box's.");

			FUCK::SeparatorText("Item pictures");
			if (Check("Show item pictures", v.showIcons, "Shows each item's picture from the icon pack. Off: names only.")) {
				Equipment::RequestScan();
			}
			FUCK::Text("Icon pack: %d pictures", static_cast<int>(IconPack::FileCount()));
			FUCK::TextDisabled("%s", "Data/Magelight/EnhancedCharacterMenu/icons/<plugin>/<form ID>.png, or icons/types/<type>.png");
			if (FUCK::Button("Look for new pictures")) {
				SKSE::GetTaskInterface()->AddTask([] {
					IconPack::Rescan();
					Equipment::RequestScan();
				});
			}
			FUCK::SetTooltip("Reads the icons folder again. It's also read each time the inventory opens.");
			FUCK::SameLine();
			static std::atomic_int listed{ -2 };
			if (FUCK::Button("Write the icon list")) {
				SKSE::GetTaskInterface()->AddTask([] { listed = IconPack::WriteList(); });  // one-shot
			}
			FUCK::SetTooltip("Writes icon-list.csv next to the icons folder: every weapon, armour, torch, spell, power and shout in "
							 "your load order, the file name its picture needs, and whether the pack has it.");
			if (const int count = listed.load(); count >= 0) {
				FUCK::Text("Wrote %d items to icon-list.csv (MO2: in Overwrite)", count);
			} else if (count == -1) {
				FUCK::Text("%s", "Couldn't write icon-list.csv, see the log");
			}

			if (FUCK::Button("Reset layout")) {
				Settings::ResetLayout();
				logger::info("[Layout] reset");
			}
		}

		void DrawDiagnostics()
		{
			if (!FUCK::CollapsingHeader("Diagnostics")) {
				return;
			}
			auto*       screen = CharacterScreen::GetSingleton();
			auto*       camera = CameraOverride::GetSingleton();
			const auto  state  = camera->GetState();
			const char* reason = camera->Reason();

			FUCK::Text("Plugin version: %s", Version::NAME.data());
			FUCK::Text("Show Player In Inventory: %s", GetModuleHandleW(L"ShowPlayerInInventory.dll") ? "loaded" : "NOT loaded");
			FUCK::Text("Menu Studio: %s", GetModuleHandleW(L"MenuStudio.dll") ? "loaded" : "not loaded");
			FUCK::Text("Inventory open: %s", screen->InventoryOpen() ? "yes" : "no");
			FUCK::Text("Showing: %s", screen->Showing() ? "character screen" : "item list");
			FUCK::Text("Item list found at: %s", screen->ListPath());
			FUCK::Text("Camera: %s", CameraOverride::StateName(state));
			if (reason && *reason) {
				FUCK::TextWrapped("Why: %s", reason);
			}
			const auto page = Page::GetStatus();
			FUCK::Text("Magelight UI: %s", page.host.c_str());
			FUCK::Text("Page loaded: %s, has the mouse: %s, open: %s", page.domReady ? "yes" : "no", page.uiMode ? "yes" : "no",
				Page::IsOpen() ? "yes" : "no");
			if (!page.lastError.empty()) {
				FUCK::TextWrapped("Last page problem: %s", page.lastError.c_str());
			}
			FUCK::Text("Icon pack: %d pictures", static_cast<int>(IconPack::FileCount()));
			FUCK::TextDisabled("%s", "The same details are written to EnhancedCharacterMenu.log in the SKSE log folder.");
		}

		void DrawPage()
		{
			DrawGeneral();
			DrawCamera();
			DrawLayout();
			DrawDiagnostics();
		}

		class SettingsTool final : public FUCK::ITool
		{
		public:
			const char* Name() const override { return "Enhanced Character Menu"; }
			void        Draw() override { DrawPage(); }

			// FLICK hands every tool the game's input, on the main thread
			bool OnAsyncInput(const void* a_event) override
			{
				auto& key = Settings::toggleKey;
				if (key.isBinding) {
					if (FUCK::UpdateManagedHotkey(a_event, key)) {
						Settings::SaveKeys();
						logger::info("Toggle key bound to 0x{:X}", key.kKey);
						return true;
					}
					return false;
				}

				auto* screen = CharacterScreen::GetSingleton();
				if (!Settings::values.enabled || !screen->InventoryOpen() || FUCK::IsMenuOpen()) {
					return false;
				}

				if (FUCK::ProcessManagedHotkey(a_event, key)) {
					screen->Toggle();
					return true;
				}

				// while the page shows it has the wheel, and asks for the zoom itself
				if (screen->Showing() && Settings::values.centreCamera && Settings::values.wheelZoom && !Page::IsOpen()) {
					if (FUCK::IsInputPressed(a_event, FUCK::Keys::kMouse_WheelUp)) {
						screen->Zoom(+1);
						return true;
					}
					if (FUCK::IsInputPressed(a_event, FUCK::Keys::kMouse_WheelDown)) {
						screen->Zoom(-1);
						return true;
					}
				}
				return false;
			}

			void OnClose() override { FUCK::AbortManagedHotkey(Settings::toggleKey); }
		};

		SettingsTool g_tool;
	}

	bool Register()
	{
		if (!FUCK::Connect("EnhancedCharacterMenu")) {
			logger::error("Couldn't connect to FLICK. Is FLICK installed and up to date? The character screen is off.");
			return false;
		}
		FUCK::RegisterTool(&g_tool);
		logger::info("Connected to FLICK and registered the settings page");
		return true;
	}
}
