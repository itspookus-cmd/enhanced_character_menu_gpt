#include "Page.h"
#include "MenuPolicy.h"

#include "CameraOverride.h"
#include "CharacterScreen.h"
#include "Equipment.h"
#include "ItemInfo.h"
#include "Settings.h"

// Magelight's header brings in <windows.h>: keep its min/max macros out
#ifndef NOMINMAX
#	define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#	define WIN32_LEAN_AND_MEAN
#endif
#include "Magelight/MagelightUI_API.h"

#include <chrono>
#include <filesystem>
#include <sstream>

namespace ECM::Page
{
	namespace ML = MAGELIGHT_API;

	namespace
	{
		const ML::MagelightApi4* g_api  = nullptr;
		ML::ModId                g_mod  = 0;
		ML::ViewId               g_view = 0;

		std::atomic_bool g_open{ false };       // shown, UI mode asked for
		std::atomic_bool g_releasing{ false };  // our own release: its UIModeExited isn't the player's Escape
		std::atomic_bool g_domReady{ false };
		std::atomic_bool g_uiMode{ false };

		std::mutex  g_statusLock;
		std::string g_host = "not looked for yet";
		std::string g_lastError;
		std::string g_lastState;  // most recent layout and player header
		std::shared_ptr<const Equipment::Snapshot> g_sent;
		std::uint32_t g_session = 0;
		bool g_rendered = false;
		bool g_failed = false;
		using Clock = std::chrono::steady_clock;
		Clock::time_point g_deadline{};
		Clock::time_point g_nextHeader{};
		void RequestInput();

		// Magelight's last error for us, never null
		std::string LastError()
		{
			const char* text = g_api ? g_api->GetLastErrorMessage(g_mod) : nullptr;
			return text && *text ? text : "no reason given";
		}

		void SetError(std::string a_error)
		{
			logger::warn("[Page] {}", a_error);
			std::scoped_lock lock{ g_statusLock };
			g_lastError = std::move(a_error);
		}

		std::string PagePath()
		{
			wchar_t buffer[MAX_PATH]{};
			GetModuleFileNameW(nullptr, buffer, MAX_PATH);
			const auto path = std::filesystem::path(buffer).parent_path() / L"Data" / L"Magelight" / L"EnhancedCharacterMenu" / L"views" /
			                  L"screen" / L"index.html";
			const auto text = path.u8string();
			return std::string(reinterpret_cast<const char*>(text.data()), text.size());
		}

		void CloseInventory()
		{
			if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
				queue->AddMessage(RE::InventoryMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
			}
		}

		// ---- what the page is sent

		const char* KindName(Equipment::Kind a_kind)
		{
			switch (a_kind) {
			case Equipment::Kind::kSpell: return "spell";
			case Equipment::Kind::kShout: return "shout";
			default:                      return "item";
			}
		}

		// the header, stats column and footer: who the player is and how they stand
		std::string PlayerJson()
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!player) {
				return "{}";
			}
			auto*      avo = player->AsActorValueOwner();
			const auto av  = [&](RE::ActorValue a_value) { return avo ? avo->GetActorValue(a_value) : 0.0f; };

			float xp = 0.0f;
			if (auto* skills = player->GetInfoRuntimeData().skills; skills && skills->data && skills->data->levelThreshold > 0.0f) {
				xp = std::clamp(skills->data->xp / skills->data->levelThreshold, 0.0f, 1.0f);
			}
			const char* name = player->GetName();
			auto*       race = player->GetRace();
			const char* raceName = race ? race->GetName() : nullptr;

			return fmt::format(
				R"({{"name":{},"race":{},"level":{},"xp":{:.3f},"armor":{},"health":{},"magicka":{},"stamina":{},"weight":{},"weightMax":{},"gold":{}}})",
				ItemInfo::Quote(name ? name : ""), ItemInfo::Quote(raceName ? raceName : ""), player->GetLevel(), xp,
				std::lround(player->CalcArmorRating()), std::lround(av(RE::ActorValue::kHealth)), std::lround(av(RE::ActorValue::kMagicka)),
				std::lround(av(RE::ActorValue::kStamina)), std::lround(av(RE::ActorValue::kInventoryWeight)),
				std::lround(av(RE::ActorValue::kCarryWeight)), player->GetGoldAmount());
		}

		std::string StateJson(const std::shared_ptr<const Equipment::Snapshot>& snapshot)
		{
			using ItemInfo::Quote;
			const auto& v = Settings::values;

			std::string offsets;
			for (const auto& offset : Settings::boxOffsets) {
				offsets += fmt::format("{}[{:g},{:g}]", offsets.empty() ? "" : ",", offset.x, offset.y);
			}
			std::string json = fmt::format(
				R"({{"session":{},"layout":{{"boxSize":{:g},"boxGap":{:g},"leftX":{:g},"rightX":{:g},"columnY":{:g},"boxOpacity":{:g},)"
				R"("showLabels":{},"showCounts":{},"showIcons":{},"gridColumns":{},"gridRows":{},"cellScale":{:g},"rows":{},"offsets":[{}]}},)"
				R"("player":{},"boxes":[)",
				g_session, v.boxSize, v.boxGap, v.leftColumnX, v.rightColumnX, v.columnY, v.boxOpacity, v.showLabels, v.showCounts, v.showIcons,
				v.gridColumns, v.gridRows, v.gridCellScale, Equipment::ROWS, offsets, PlayerJson());

			if (g_sent == snapshot && g_lastState == json) return {};
			g_sent = snapshot;
			g_lastState = json;
			for (std::size_t i = 0; i < Settings::BOX_COUNT; ++i) {
				const auto& info  = Equipment::SLOTS[i];
				const auto& state = (*snapshot)[i];
				std::string items;
				for (const auto& c : state.candidates) {
					items += fmt::format(
						R"({}{{"formID":{},"listIndex":{},"name":{},"count":{},"kind":"{}","equipped":{},"favorite":{},"tier":{},"quality":{},)"
						R"("enchanted":{},"icon":{}}})",
						items.empty() ? "" : ",", c.formID, c.listIndex, Quote(c.name), c.count, KindName(c.kind), c.equipped, c.favorite, c.tier,
						c.quality, c.enchanted, Quote(c.icon));
				}
				json += fmt::format(
					R"({}{{"box":{},"label":{},"left":{},"row":{},"spare":{},"available":{},"note":{},"name":{},"formID":{},"listIndex":{},)"
					R"("count":{},"tier":{},"quality":{},"enchanted":{},"icon":{},"items":[{}]}})",
					i ? "," : "", i, Quote(info.label), info.leftColumn, info.row, false, state.available,
					Quote(state.note), Quote(state.name), state.formID, state.listIndex, state.count, state.tier, state.quality, state.enchanted,
					Quote(state.icon), items);
			}
			json += "]}";
			return json;
		}

		void Send(const char* a_channel, const std::string& a_json)
		{
			if (g_api && g_view) {
				g_api->InteropCall(g_view, a_channel, a_json.c_str());
			}
		}

		// ---- what the page asks, on the game thread

		const Equipment::Candidate* FindCandidate(const Equipment::Snapshot& a_snapshot, std::size_t a_box, RE::FormID a_formID,
			std::int32_t a_list)
		{
			if (a_box >= Settings::BOX_COUNT) {
				return nullptr;
			}
			for (const auto& c : a_snapshot[a_box].candidates) {
				if (c.formID == a_formID && c.listIndex == a_list) {
					return &c;
				}
			}
			return nullptr;
		}

		void Handle(const std::string& a_command)
		{
			std::istringstream in(a_command);
			std::string        verb;
			in >> verb;
			auto* screen = CharacterScreen::GetSingleton();

			if (verb == "frame") {
				screen->Update(nullptr, 0.0f);
				return;
			}
			if (verb == "rendered") {
				std::uint32_t session = 0;
				if (in >> session && session == g_session && IsOpen() && !g_failed && !g_rendered) {
					g_rendered = true;
					if (!g_uiMode.load()) RequestInput();
					if (g_failed) screen->RestoreInventory();
				}
				return;
			}
			if (verb == "failed") {
				std::uint32_t session = 0;
				if (in >> session && session == g_session && IsOpen()) {
					g_failed = true;
					SetError("The page failed to render the inventory");
					screen->RestoreInventory();
				}
				return;
			}
			if (verb != "ready" && verb != "card" && !Ready()) return;
			logger::info("[Page] {}", a_command);

			if (verb == "equip" || verb == "unequip" || verb == "favorite") {
				std::size_t  box    = 0;
				RE::FormID   formID = 0;
				std::int32_t list   = -1;
				if (!(in >> box >> formID >> list)) return;
				const auto snapshot  = Equipment::Get();
				const auto candidate = FindCandidate(*snapshot, box, formID, list);
				if (!candidate || (verb == "unequip" && !candidate->equipped)) {
					SetError(fmt::format("{}: no {:08X} (copy {}) for box {} any more", verb, formID, list, box));
					return;
				}
				Equipment::Queue({ box, *candidate, verb == "unequip", verb == "favorite" });
				screen->ApplyPendingEquips();
			} else if (verb == "card") {
				RE::FormID   formID = 0;
				std::int32_t list   = -1;
				in >> formID >> list;
				// the name as the inventory shows it (a renamed or enchanted copy), from the scan
				std::string name;
				const auto  snapshot = Equipment::Get();
				for (const auto& state : *snapshot) {
					for (const auto& c : state.candidates) {
						if (c.formID == formID && c.listIndex == list) {
							name = c.name;
						}
					}
				}
				if (list >= 0 && name.empty()) return;
				if (name.empty()) {
					if (auto* form = RE::TESForm::LookupByID(formID)) {
						if (const auto* base = form->GetName()) name = base;
					}
				}
				Send("ecm_card", ItemInfo::CardJson(formID, list, name));
			} else if (verb == "zoom") {
				int direction = 0;
				in >> direction;
				if (Settings::values.wheelZoom && Settings::values.centreCamera && direction) {
					screen->Zoom(direction > 0 ? 1 : -1);
				}
			} else if (verb == "close") {
				CloseInventory();
			} else if (verb == "menu") {
				// the header's tabs
				std::string which;
				in >> which;
				if (which == "inventory") {
					screen->Toggle();  // the game's item list
				} else if (which == "settings") {
					screen->Toggle();  // the page lets go of the mouse; FLICK's settings open over the item list
					FUCK::SetMenuOpen(true);
				} else {
					std::string_view menu;
					if (which == "map") {
						menu = RE::MapMenu::MENU_NAME;
					} else if (which == "skills") {
						menu = RE::StatsMenu::MENU_NAME;
					} else if (which == "magic") {
						menu = RE::MagicMenu::MENU_NAME;
					} else if (which == "journal") {
						menu = RE::JournalMenu::MENU_NAME;
					}
					if (menu.empty()) {
						SetError(fmt::format("no menu called {}", which));
						return;
					}
					// the inventory closes first, as the game's own tween menu does
					CloseInventory();
					if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
						queue->AddMessage(menu, RE::UI_MESSAGE_TYPE::kShow, nullptr);
					}
				}
			} else if (verb == "ready") {
				g_lastState.clear();  // send it all again
			}
		}

		void RunOnGameThread(void* a_user)
		{
			std::unique_ptr<std::string> command(static_cast<std::string*>(a_user));
			Handle(*command);
		}

		// on Magelight's page thread: copy, and carry it out on the game thread
		void OnPageMessage(ML::ViewId, const char* a_argument, void*)
		{
			auto* copy = new std::string(a_argument ? a_argument : "");
			if (g_api->PostGameTask(&RunOnGameThread, copy) != ML::Result::Ok) {
				delete copy;
			}
		}

		// Magelight's events, on the game thread
		void OnEvent(const ML::EventData* a_event, void*)
		{
			if (!a_event || (a_event->view && a_event->view != g_view)) {
				return;
			}
			switch (a_event->type) {
			case ML::Event::ViewReloaded:
				if (IsOpen()) {
					++g_session;
					g_rendered = false;
					g_deadline = Clock::now() + std::chrono::seconds(5);
				}
				[[fallthrough]];
			case ML::Event::ViewDomReady:
				g_domReady  = true;
				g_lastState.clear();
				logger::info("[Page] page ready");
				break;
			case ML::Event::ViewLoadFailed:
				g_domReady = false;
				g_failed = true;
				SetError(fmt::format("the page didn't load: {}", a_event->detail ? a_event->detail : "?"));
				break;
			case ML::Event::UIModeEntered:
				g_releasing = false;
				if (!IsOpen() || g_failed) {
					g_api->ReleaseUIMode(g_mod);
					break;
				}
				g_uiMode = true;
				logger::info("[Page] has the mouse and keys");
				break;
			case ML::Event::UIModeRefused:
				g_failed = true;
				g_uiMode = false;
				SetError(fmt::format("Magelight didn't give the page the mouse: {}", a_event->detail ? a_event->detail : "?"));
				break;
			case ML::Event::UIModeExited:
				g_uiMode = false;
				if (g_releasing.exchange(false)) {
					break;  // ours
				}
				if (g_open.load() && !g_failed) {
					// Escape, or something else took the input: close the inventory as Escape would
					logger::info("[Page] left UI mode (Escape?), closing the inventory");
					g_open = false;
					g_api->ShowView(g_view, false);
					CloseInventory();
				}
				break;
			case ML::Event::ConsoleMessage:
				if (a_event->x >= 1) {
					logger::warn("[Page] page {}: {} (line {})", a_event->x == 2 ? "error" : "warning", a_event->detail ? a_event->detail : "",
						a_event->y);
				}
				break;
			case ML::Event::RenderDead:
				g_failed = true;
				SetError("Magelight turned its overlay off for this session (see Magelight.log)");
				break;
			default:
				break;
			}
			if (g_failed && IsOpen()) CharacterScreen::GetSingleton()->RestoreInventory();
		}
	}

	void Register()
	{
		g_api = ML::RequestApi4();
		if (!g_api) {
			std::scoped_lock lock{ g_statusLock };
			g_host = "not installed (Magelight UI 1.8.0 or newer is needed)";
			logger::error("[Page] Magelight UI isn't installed. The character screen needs it");
			return;
		}
		{
			std::scoped_lock lock{ g_statusLock };
			g_host = g_api->hostVersion ? g_api->hostVersion : "?";
		}
		logger::info("[Page] Magelight UI {} found", g_api->hostVersion ? g_api->hostVersion : "?");

		ML::ModDesc desc{};
		desc.size           = sizeof(desc);
		desc.modId          = MOD_ID;
		desc.displayName    = "Enhanced Character Menu";
		desc.modVersion     = 0;
		desc.minHostVersion = ML::PackVersion(1, 8, 0);
		desc.callbackThread = ML::CallbackThread::GameThread;
		desc.onEvent        = &OnEvent;
		desc.onLog          = nullptr;
		desc.user           = nullptr;
		desc.sessionName    = nullptr;
		if (g_api->RegisterMod(&desc, &g_mod) != ML::Result::Ok) {
			SetError(fmt::format("Magelight refused the mod: {}", LastError()));
			std::scoped_lock lock{ g_statusLock };
			g_host += " (too old? 1.8.0 or newer is needed)";
			g_api = nullptr;
			return;
		}

		const auto     path = PagePath();
		ML::ViewDesc   view{};
		view.size         = sizeof(view);
		view.name         = "screen";
		view.htmlPath     = path.c_str();
		view.anchor       = ML::Anchor::TopLeft;
		view.fullscreen   = true;
		view.clickThrough = false;
		view.startVisible = false;
		view.layer        = ML::Layer::Panel;
		view.uiScale      = 0.0f;
		view.onDomReady   = nullptr;
		if (g_api->CreateViewEx(g_mod, &view, &g_view) != ML::Result::Ok || !g_view) {
			SetError(fmt::format("Magelight couldn't make the page ({}): {}", path, LastError()));
			g_view = 0;
			return;
		}
		if (g_api->RegisterJSListenerEx(g_view, "ecm_send", &OnPageMessage, nullptr) != ML::Result::Ok) {
			SetError(fmt::format("couldn't listen to the page: {}", LastError()));
			g_view = 0;
			return;
		}
		logger::info("[Page] view made for {}", path);
	}

	bool Available()
	{
		return g_api && g_view;
	}

	bool IsOpen()
	{
		return g_open.load();
	}

	void Open()
	{
		if (!Available() || g_open.exchange(true)) {
			return;
		}
		++g_session;
		g_rendered = false;
		g_failed = false;
		g_deadline = Clock::now() + std::chrono::seconds(5);
		g_lastState.clear();
		g_sent.reset();
		g_api->ShowView(g_view, true);
	}

	bool Ready()
	{
		return IsOpen() && Policy::ChooseDisplay(g_rendered, g_uiMode.load(), g_failed, false) == Policy::Display::Character;
	}

	namespace
	{
		void RequestInput()
		{
			std::uint32_t flags = ML::kUIModeFlagNone;
			if (g_api->hostVersionNumber >= 10800) {
				flags |= ML::kUIModeFlagPassPolledKeys;  // the toggle key and FLICK still read the keyboard
			}
			if (auto* player = RE::PlayerCharacter::GetSingleton()) {
				// unverified which the game's own number is: compare with the item list's
				const auto* avo = player->AsActorValueOwner();
				logger::info("[Page] armour rating shown {:.1f} (damage resist {:.1f})", player->CalcArmorRating(),
					avo ? avo->GetActorValue(RE::ActorValue::kDamageResist) : 0.0f);
			}
			const auto result = g_api->RequestUIMode(g_view, flags);
			logger::info("[Page] opened, UI mode asked for: {}", std::to_underlying(result));
			if (result != ML::Result::Ok) {
				g_failed = true;
				SetError(fmt::format("Magelight didn't give the page the mouse ({}): {}", std::to_underlying(result), LastError()));
			}
		}
	} // namespace

	void Close()
	{
		if (!Available() || !g_open.exchange(false)) {
			return;
		}
		bool withdrawn = false;
		if (g_api->hostVersionNumber >= 10100 && g_api->QueryCapability("uimodecancel") == 1) {
			withdrawn = g_api->CancelUIModeRequest(g_mod) == ML::Result::Ok;  // an entry that hasn't run yet
		}
		if (!withdrawn && g_uiMode.load()) {
			g_releasing = true;
			g_api->ReleaseUIMode(g_mod);
		}
		g_uiMode = false;
		g_rendered = false;
		g_api->ShowView(g_view, false);
		logger::info("[Page] closed");
	}

	void Tick()
	{
		if (!Available() || !g_open.load()) {
			return;
		}
		const auto now = Clock::now();
		if (Policy::ChooseDisplay(g_rendered, g_uiMode.load(), g_failed, now >= g_deadline) == Policy::Display::Inventory) {
			if (!g_failed) SetError("Timed out waiting for the character screen or input");
			Close();
			return;
		}
		const auto snapshot = Equipment::Get();
		if (snapshot == g_sent && !g_lastState.empty() && now < g_nextHeader) return;
		g_nextHeader = now + std::chrono::milliseconds(100);
		if (auto json = StateJson(snapshot); !json.empty()) Send("ecm_state", json);
	}

	Status GetStatus()
	{
		Status status;
		{
			std::scoped_lock lock{ g_statusLock };
			status.host      = g_host;
			status.lastError = g_lastError;
		}
		status.domReady = g_domReady.load();
		status.uiMode   = g_uiMode.load();
		return status;
	}
}
