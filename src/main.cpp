#include "CharacterScreen.h"
#include "Equipment.h"
#include "Page.h"
#include "Settings.h"
#include "SettingsUI.h"

namespace
{
	void InitializeLog()
	{
		auto path = SKSE::log::log_directory();
		if (!path) {
			SKSE::stl::report_and_fail("Failed to find the SKSE log directory"sv);
		}

		*path /= fmt::format("{}.log", Version::PROJECT);
		auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
		auto log = std::make_shared<spdlog::logger>("global log"s, std::move(sink));

		log->set_level(spdlog::level::info);
		log->flush_on(spdlog::level::info);

		spdlog::set_default_logger(std::move(log));
		spdlog::set_pattern("[%H:%M:%S.%e] [%l] %v"s);

		logger::info("{} v{}", Version::PROJECT, Version::NAME);
	}

	void OnDataLoaded()
	{
		// FLICK first: the settings, the hotkey and the camera go through it
		if (!ECM::SettingsUI::Register()) {
			return;
		}
		ECM::Settings::Load();
		// the boxes, grid and card are a Magelight page
		ECM::Page::Register();
		if (!ECM::Page::Available()) {
			logger::error("No page, so no character screen: the inventory stays as it is");
			return;
		}
		ECM::CharacterScreen::GetSingleton()->Install();

		if (!GetModuleHandleW(L"ShowPlayerInInventory.dll")) {
			logger::warn("Show Player In Inventory isn't loaded. The boxes will show, but the character won't be framed.");
		}
		logger::info("Ready");
	}
}

SKSE_EXPORT constinit auto SKSEPlugin_Version = []() {
	SKSE::PluginVersionData v;
	v.PluginVersion({ Version::MAJOR, Version::MINOR, Version::PATCH });
	v.PluginName("EnhancedCharacterMenu");
	v.AuthorName("itspookus");
	v.UsesAddressLibrary();
	v.UsesUpdatedStructs();
	v.CompatibleVersions({ SKSE::RUNTIME_SSE_LATEST });
	return v;
}();

SKSE_PLUGIN_QUERY(const SKSE::QueryInterface* a_skse, SKSE::PluginInfo* a_info)
{
	a_info->infoVersion = SKSE::PluginInfo::kVersion;
	a_info->name = "EnhancedCharacterMenu";
	a_info->version = Version::MAJOR;
	return !a_skse->IsEditor();
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	InitializeLog();
	SKSE::Init(a_skse, false);
	ECM::Equipment::RegisterSerialization();

	SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* a_msg) {
		if (a_msg->type == SKSE::MessagingInterface::kDataLoaded) {
			OnDataLoaded();
		}
	});
	return true;
}
