#include "Settings.h"

#include <cctype>
#include <charconv>
#include <fstream>
#include <optional>
#include <string_view>

namespace
{
	[[nodiscard]] std::string_view Trim(std::string_view a_text)
	{
		const auto first = a_text.find_first_not_of(" \t\r");
		if (first == std::string_view::npos) {
			return {};
		}
		return a_text.substr(first, a_text.find_last_not_of(" \t\r") - first + 1);
	}

	[[nodiscard]] std::optional<int> ParseNumber(std::string_view a_text, int a_base)
	{
		int        value = 0;
		const auto last = a_text.data() + a_text.size();
		const auto [end, error] = std::from_chars(a_text.data(), last, value, a_base);
		return error == std::errc{} && end == last ? std::optional(value) : std::nullopt;
	}

	[[nodiscard]] std::optional<int> ParseKey(std::string_view a_text)
	{
		if (a_text.empty()) {
			return std::nullopt;
		}

		const auto first = static_cast<char>(std::toupper(static_cast<unsigned char>(a_text.front())));
		if (a_text.size() == 1) {  // letters and digits are their own virtual-key codes
			const bool valid = (first >= 'A' && first <= 'Z') || (first >= '0' && first <= '9');
			return valid ? std::optional<int>(first) : std::nullopt;
		}
		if (a_text.starts_with("0x") || a_text.starts_with("0X")) {
			const auto code = ParseNumber(a_text.substr(2), 16);
			return code && *code > 0 && *code < 0xFF ? code : std::nullopt;
		}
		if (first == 'F') {
			const auto number = ParseNumber(a_text.substr(1), 10);
			return number && *number >= 1 && *number <= 12 ? std::optional(0x70 + *number - 1) : std::nullopt;
		}
		return std::nullopt;
	}
}

Settings Settings::Load(const std::filesystem::path& a_path)
{
	Settings      settings;
	std::ifstream in(a_path);
	for (std::string line; std::getline(in, line);) {
		const auto text = Trim(line);
		const auto split = text.find('=');
		if (text.empty() || text.front() == ';' || split == std::string_view::npos) {
			continue;
		}

		const auto name = Trim(text.substr(0, split));
		const auto value = Trim(text.substr(split + 1));
		if (name == "sLockKey") {
			settings.lockKey = ParseKey(value).value_or(settings.lockKey);
		} else if (name == "sMarker") {
			settings.marker = value.empty() ? "" : std::string(value) + ' ';
		}
	}
	return settings;
}
