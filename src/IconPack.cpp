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
		};

		std::mutex                            g_lock;
		std::unordered_map<std::string, File> g_byPath;  // lower-case path without extension
		std::unordered_map<std::string, File> g_byName;  // the file name's letters and digits, lower case
		std::unordered_map<std::string, File> g_byIndex;  // an index.csv's item names, the same way
		std::size_t                           g_count = 0;
		std::unordered_map<std::string, std::string> g_aliases;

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

		// one CSV line's fields; quotes may hold commas, and "" is a quote
		std::vector<std::string> Fields(std::string_view a_line)
		{
			std::vector<std::string> out(1);
			bool                     quoted = false;
			for (std::size_t i = 0; i < a_line.size(); ++i) {
				const char c = a_line[i];
				if (quoted) {
					if (c == '"' && i + 1 < a_line.size() && a_line[i + 1] == '"') {
						out.back() += '"';
						++i;
					} else if (c == '"') {
						quoted = false;
					} else {
						out.back() += c;
					}
				} else if (c == '"') {
					quoted = true;
				} else if (c == ',') {
					out.emplace_back();
				} else if (c != '\r') {
					out.back() += c;
				}
			}
			return out;
		}

		// an index.csv: name,file[,...] with a header line. file is from the index's own folder
		void ReadIndex(const std::filesystem::path& a_index, const std::filesystem::path& a_root,
			std::unordered_map<std::string, File>& a_out)
		{
			std::ifstream in(a_index, std::ios::binary);
			if (!in) {
				logger::warn("[IconPack] couldn't read {}", Utf8(a_index));
				return;
			}
			std::error_code ec;
			const auto      folder = a_index.parent_path();
			std::string     line;
			std::size_t     added = 0, missing = 0;
			bool            header = true;
			while (std::getline(in, line)) {
				if (header) {
					header = false;
					continue;
				}
				const auto fields = Fields(line);
				if (fields.size() < 2 || fields[0].empty() || fields[1].empty()) {
					continue;
				}
				const auto file = folder / std::filesystem::path(std::u8string(fields[1].begin(), fields[1].end()));
				if (!std::filesystem::exists(file, ec)) {
					++missing;
					continue;
				}
				auto relative = Utf8(std::filesystem::relative(file, a_root, ec));
				std::ranges::replace(relative, '\\', '/');
				if (a_out.try_emplace(Key(fields[0]), File{ relative }).second) {
					++added;
				}
			}
			logger::info("[IconPack] {}: {} names{}", Utf8(a_index), added, missing ? fmt::format(", {} pictures missing", missing) : "");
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

		std::optional<File> ByName(std::string_view a_name, bool a_index)
		{
			const auto key = Key(a_name);
			if (key.empty()) {
				return std::nullopt;
			}
			std::scoped_lock lock{ g_lock };
			const auto&      map = a_index ? g_byIndex : g_byName;
			const auto       it  = map.find(key);
			return it != map.end() ? std::optional<File>{ it->second } : std::nullopt;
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
		std::unordered_map<std::string, File> byIndex;
		std::vector<std::filesystem::path>    indexes;
		std::size_t                           count = 0;
		const std::filesystem::path           root  = std::filesystem::path(ROOT);
		const std::filesystem::path           icons = root / "icons";
		std::unordered_map<std::string, std::string> aliases;
		std::ifstream forms(root / "forms.csv");
		std::string row;
		std::getline(forms, row);
		while (std::getline(forms, row)) {
			const auto fields = Fields(row);
			if (fields.size() == 2 && !fields[0].empty() && !fields[1].empty()) {
				aliases[Lower("icons/" + fields[0])] = fields[1];
			}
		}
		std::error_code                       ec;
		for (auto it = std::filesystem::recursive_directory_iterator(icons, ec); !ec && it != std::filesystem::recursive_directory_iterator();
			 it.increment(ec)) {
			if (!it->is_regular_file(ec)) {
				continue;
			}
			const auto ext = Lower(Utf8(it->path().extension()));
			if (Lower(Utf8(it->path().filename())) == "index.csv") {
				indexes.push_back(it->path());
				continue;
			}
			if (std::ranges::find(EXTENSIONS, ext) == EXTENSIONS.end()) {
				continue;
			}
			auto relative = Utf8(std::filesystem::relative(it->path(), root, ec));
			std::ranges::replace(relative, '\\', '/');
			const File file{ relative };
			byPath.try_emplace(Lower(relative.substr(0, relative.size() - ext.size())), file);
			if (const auto name = Key(Utf8(it->path().stem())); !name.empty()) {
				if (!byName.try_emplace(name, file).second) {
					logger::info("[IconPack] {} has the same name as {}; the first is used", relative, byName[name].path);
				}
			}
			++count;
		}
		std::ranges::sort(indexes);
		for (const auto& index : indexes) {
			ReadIndex(index, root, byIndex);
		}
		logger::info("[IconPack] {}: {} pictures, {} names in indexes", Utf8(icons), count, byIndex.size());
		{
			std::scoped_lock lock{ g_lock };
			g_aliases = std::move(aliases);
			g_byPath  = std::move(byPath);
			g_byName  = std::move(byName);
			g_byIndex = std::move(byIndex);
			g_count   = count;
		}
		ItemInfo::LoadRarityList();
	}

	std::string OwnPath(RE::TESForm* a_form)
	{
		const auto stem = a_form ? Stem(a_form) : std::string{};
		return stem.empty() ? std::string{} : stem + ".png";
	}

	std::string CanonicalName(RE::TESForm* form)
	{
		if (!form) return {};
		const auto key = Lower(Stem(form));
		std::scoped_lock lock{ g_lock };
		if (const auto it = g_aliases.find(key); it != g_aliases.end()) return it->second;
		const auto* name = form->GetName();
		return name ? name : "";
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
				found.how  = a_how;
				return true;
			}
			return false;
		};
		if (const auto stem = Stem(a_form); !stem.empty() && use(ByPath(stem), "form ID")) {
			return found;
		}
		const auto name = CanonicalName(a_form);
		if (!name.empty()) {
			if (use(ByName(name, true), "index") || use(ByName(name, false), "name")) {
				return found;
			}
			// "Steel Battleaxe of Fiery Souls" -> "Steel Battleaxe"
			const std::string_view full{ name };
			if (const auto of = full.find(" of "); of != std::string_view::npos && of > 0) {
				const auto stem = full.substr(0, of);
				if (use(ByName(stem, true), "index without of") || use(ByName(stem, false), "name without of")) {
					return found;
				}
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
		for (auto* ammo : dh->GetFormArray<RE::TESAmmo>()) {
			if (ammo && ammo->GetPlayable()) write(ammo);
		}
		for (auto* item : dh->GetFormArray<RE::AlchemyItem>()) {
			if (item && !item->IsPoison()) write(item);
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

	std::string NameKey(std::string_view a_text)
	{
		return Key(a_text);
	}
}
