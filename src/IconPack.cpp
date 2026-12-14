#include "IconPack.h"

#include "ItemInfo.h"

#include <filesystem>
#include <fstream>
#include <unordered_map>

namespace ECM::IconPack
{
	namespace
	{
		constexpr std::array<std::string_view, 3> EXTENSIONS{ ".png", ".jpg", ".webp" };

		struct File
		{
			std::string path;  // from the mod's folder, with '/'
			int         tier = -1;
		};

		std::mutex                            g_lock;
		std::unordered_map<std::string, File> g_byPath;  // lower-case path without extension
		std::unordered_map<std::string, File> g_byName;  // the file name's letters and digits, lower case
		std::size_t                           g_count = 0;

		std::string Lower(std::string a_text)
		{
			for (auto& c : a_text) {
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			}
			return a_text;
		}

		// "Mehrunes' Razor" and "Mehrunes_Razor" both become "mehrunesrazor". other bytes (accented letters in UTF-8) are kept
		std::string Key(std::string_view a_text)
		{
			std::string out;
			for (const char c : a_text) {
				const auto u = static_cast<unsigned char>(c);
				if (u >= 0x80) {
					out += c;
				} else if (std::isalnum(u)) {
					out += static_cast<char>(std::tolower(u));
				}
			}
			return out;
		}

		std::string Utf8(const std::filesystem::path& a_path)
		{
			const auto text = a_path.u8string();
			return std::string(reinterpret_cast<const char*>(text.data()), text.size());
		}

		// a folder named for a tier gives its pictures that tier. "uncommon" is checked before "common"
		int TierOfFolder(std::string_view a_folders)
		{
			const auto lower = Lower(std::string{ a_folders });
			using T          = ItemInfo::Tier;
			const std::array<std::pair<std::string_view, T>, 6> words{ { { "mythic", T::kMythic }, { "legendary", T::kLegendary },
				{ "epic", T::kEpic }, { "uncommon", T::kUncommon }, { "rare", T::kRare }, { "common", T::kCommon } } };
			for (const auto& [word, tier] : words) {
				if (lower.find(word) != std::string::npos) {
					return std::to_underlying(tier);
				}
			}
			return -1;
		}

		// "icons/Skyrim.esm/012EB7", the picture's path by form ID without its extension
		std::string Stem(RE::TESForm* a_form)
		{
			const auto* file = a_form->GetFile(0);
			if (!file) {
				return {};  // made in game: no plugin to file it under
			}
			const bool light = a_form->GetFormID() >> 24 == 0xFE;
			return light ? fmt::format("icons/{}/{:03X}", file->GetFilename(), a_form->GetLocalFormID() & 0xFFF)
			             : fmt::format("icons/{}/{:06X}", file->GetFilename(), a_form->GetLocalFormID() & 0xFFFFFF);
		}

		std::optional<File> ByPath(const std::string& a_stem)
		{
			std::scoped_lock lock{ g_lock };
			const auto       it = g_byPath.find(Lower(a_stem));
			return it != g_byPath.end() ? std::optional<File>{ it->second } : std::nullopt;
		}

		std::optional<File> ByName(std::string_view a_name)
		{
			const auto key = Key(a_name);
			if (key.empty()) {
				return std::nullopt;
			}
			std::scoped_lock lock{ g_lock };
			const auto       it = g_byName.find(key);
			return it != g_byName.end() ? std::optional<File>{ it->second } : std::nullopt;
		}

		std::string Csv(std::string_view a_text)
		{
			std::string out = "\"";
			for (const char c : a_text) {
				out += c == '"' ? std::string("\"\"") : std::string(1, c);
			}
			return out + "\"";
		}
	}

	void Rescan()
	{
		std::unordered_map<std::string, File> byPath;
		std::unordered_map<std::string, File> byName;
		std::size_t                           count = 0;
		const std::filesystem::path           root  = std::filesystem::path(ROOT);
		const std::filesystem::path           icons = root / "icons";
		std::error_code                       ec;
		for (auto it = std::filesystem::recursive_directory_iterator(icons, ec); !ec && it != std::filesystem::recursive_directory_iterator();
			 it.increment(ec)) {
			if (!it->is_regular_file(ec)) {
				continue;
			}
			const auto ext = Lower(Utf8(it->path().extension()));
			if (std::ranges::find(EXTENSIONS, ext) == EXTENSIONS.end()) {
				continue;
			}
			auto relative = Utf8(std::filesystem::relative(it->path(), root, ec));
			std::ranges::replace(relative, '\\', '/');
			const auto folders = Utf8(std::filesystem::relative(it->path().parent_path(), icons, ec));
			const File file{ relative, TierOfFolder(folders) };
			byPath.try_emplace(Lower(relative.substr(0, relative.size() - ext.size())), file);
			if (const auto name = Key(Utf8(it->path().stem())); !name.empty()) {
				if (!byName.try_emplace(name, file).second) {
					logger::info("[IconPack] {} has the same name as {}; the first is used", relative, byName[name].path);
				}
			}
			++count;
		}
		logger::info("[IconPack] {}: {} pictures", Utf8(icons), count);
		std::scoped_lock lock{ g_lock };
		g_byPath = std::move(byPath);
		g_byName = std::move(byName);
		g_count  = count;
	}

	std::string OwnPath(RE::TESForm* a_form)
	{
		const auto stem = a_form ? Stem(a_form) : std::string{};
		return stem.empty() ? std::string{} : stem + ".png";
	}

	Found Find(RE::TESForm* a_form)
	{
		Found found;
		if (!a_form) {
			return found;
		}
		const auto use = [&](const std::optional<File>& a_file, const char* a_how) {
			if (a_file) {
				found.path = a_file->path;
				found.tier = a_file->tier;
				found.how  = a_how;
				return true;
			}
			return false;
		};
		if (const auto stem = Stem(a_form); !stem.empty() && use(ByPath(stem), "form ID")) {
			return found;
		}
		const char* name = a_form->GetName();
		if (name && *name) {
			if (use(ByName(name), "name")) {
				return found;
			}
			// "Steel Battleaxe of Fiery Souls" -> "Steel Battleaxe"
			const std::string_view full{ name };
			if (const auto of = full.find(" of "); of != std::string_view::npos && of > 0 && use(ByName(full.substr(0, of)), "name without of")) {
				return found;
			}
		}
		use(ByPath(fmt::format("icons/types/{}", ItemInfo::Category(a_form))), "type");
		return found;
	}

	std::string PathFor(RE::TESForm* a_form)
	{
		return Find(a_form).path;
	}

	int WriteList()
	{
		auto* dh = RE::TESDataHandler::GetSingleton();
		if (!dh) {
			return -1;
		}
		Rescan();
		const auto      path = std::filesystem::path(ROOT) / "icon-list.csv";
		std::error_code ec;
		std::filesystem::create_directories(path.parent_path(), ec);
		std::ofstream out(path, std::ios::binary | std::ios::trunc);
		if (!out) {
			logger::warn("[IconPack] couldn't write {}", Utf8(path));
			return -1;
		}
		out << "\xEF\xBB\xBF";  // UTF-8, for Excel
		out << "name,type,tier,picture,found by,file by form ID,file by type,plugin,form id\n";

		int        lines = 0;
		const auto write = [&](RE::TESForm* a_form) {
			const char* name = a_form ? a_form->GetName() : nullptr;
			if (!name || !*name || !a_form->GetFile(0)) {
				return;
			}
			const auto found = Find(a_form);
			out << Csv(name) << ',' << Csv(ItemInfo::TypeName(a_form)) << ',' << Csv(ItemInfo::TierName(ItemInfo::TierOf(a_form))) << ','
				<< Csv(found.path) << ',' << Csv(found.how) << ',' << Csv(OwnPath(a_form)) << ','
				<< Csv(fmt::format("icons/types/{}.png", ItemInfo::Category(a_form))) << ',' << Csv(a_form->GetFile(0)->GetFilename()) << ','
				<< fmt::format("{:08X}", a_form->GetFormID()) << '\n';
			++lines;
		};
		for (auto* weapon : dh->GetFormArray<RE::TESObjectWEAP>()) {
			if (weapon && weapon->GetPlayable()) {
				write(weapon);
			}
		}
		for (auto* armor : dh->GetFormArray<RE::TESObjectARMO>()) {
			if (armor && armor->GetPlayable() && !armor->templateArmor) {
				write(armor);
			}
		}
		for (auto* light : dh->GetFormArray<RE::TESObjectLIGH>()) {
			if (light && light->CanBeCarried()) {
				write(light);
			}
		}
		for (auto* spell : dh->GetFormArray<RE::SpellItem>()) {
			using T = RE::MagicSystem::SpellType;
			if (!spell || spell->Is(RE::FormType::Scroll)) {
				continue;
			}
			const auto type = spell->GetSpellType();
			if (type == T::kSpell || type == T::kPower || type == T::kLesserPower || type == T::kVoicePower) {
				write(spell);
			}
		}
		for (auto* shout : dh->GetFormArray<RE::TESShout>()) {
			write(shout);
		}
		logger::info("[IconPack] wrote {} lines to {}", lines, Utf8(path));
		return lines;
	}

	std::size_t FileCount()
	{
		std::scoped_lock lock{ g_lock };
		return g_count;
	}
}
