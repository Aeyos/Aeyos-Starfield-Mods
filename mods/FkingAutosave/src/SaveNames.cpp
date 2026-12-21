#include "SaveNames.h"

#include <algorithm>
#include <format>

namespace
{
	constexpr std::size_t kMaxCharacter = 40;
	constexpr std::size_t kMaxLocation = 60;

	[[nodiscard]] std::string Describe(std::string_view a_prefix, const SaveNames::Details& a_details)
	{
		const auto character = SaveNames::Clean(a_details.character, kMaxCharacter);
		const auto location = SaveNames::Clean(a_details.location, kMaxLocation);

		auto name = std::format("{}{} ({}) - {}", a_prefix, character.empty() ? "Unknown" : character, a_details.level,
			SaveNames::FormatPlayTime(a_details.playTimeMs));
		if (!location.empty()) {
			name += " - " + location;
		}
		return name;
	}
}

namespace SaveNames
{
	std::string FormatPlayTime(std::uint64_t a_ms)
	{
		const auto seconds = a_ms / 1000;
		return std::format("{}h{:02}m{:02}s", seconds / 3600, seconds / 60 % 60, seconds % 60);
	}

	std::string Clean(std::string_view a_text, std::size_t a_maxLength)
	{
		std::string result;
		for (const char c : a_text) {
			const auto byte = static_cast<unsigned char>(c);
			const bool forbidden = byte < 0x20 || byte > 0x7E || std::string_view(R"(<>:"/\|?*)").contains(c);
			const char out = forbidden ? '_' : c;
			if (out == '_' && result.ends_with('_')) {
				continue;  // one '_' for a run, such as all the bytes of one accented letter
			}
			result += out;
		}

		// Leading spaces look odd, and Windows drops trailing dots and spaces.
		const auto trim = [&] {
			const auto last = result.find_last_not_of(" .");
			result.erase(last == std::string::npos ? 0 : last + 1);
			result.erase(0, std::min(result.find_first_not_of(' '), result.size()));
		};
		trim();
		if (result.size() > a_maxLength) {
			result.resize(a_maxLength);
			trim();
		}
		return result.find_first_not_of("._") == std::string::npos ? "" : result;
	}

	std::string Autosave(const Details& a_details)
	{
		return Describe("FAS Auto - ", a_details);
	}

	std::string Milestone(const Details& a_details)
	{
		return Describe("FAS - ", a_details);
	}

	std::string AutosavePrefix(std::string_view a_character)
	{
		const auto character = Clean(a_character, kMaxCharacter);
		return std::format("FAS Auto - {} (", character.empty() ? "Unknown" : character);
	}

	std::string MakeUnique(const std::string& a_name, const std::function<bool(const std::string&)>& a_taken)
	{
		auto name = a_name;
		for (int i = 2; a_taken(name); ++i) {
			name = std::format("{} ({})", a_name, i);
		}
		return name;
	}

	std::vector<std::string> ToDelete(std::vector<File> a_files, std::string_view a_prefix, std::size_t a_keep)
	{
		std::erase_if(a_files, [&](const File& a_file) { return !a_file.name.starts_with(a_prefix); });
		std::ranges::sort(a_files, std::ranges::greater{}, &File::time);

		std::vector<std::string> result;
		for (std::size_t i = a_keep; i < a_files.size(); ++i) {
			result.push_back(a_files[i].name);
		}
		return result;
	}
}
