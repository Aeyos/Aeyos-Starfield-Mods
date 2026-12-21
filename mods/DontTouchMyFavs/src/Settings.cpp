#include "Settings.h"

#include "Ini.h"

#include <cctype>
#include <optional>
#include <string_view>

namespace
{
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
			const auto code = Ini::ParseInt(a_text.substr(2), 16);
			return code && *code > 0 && *code < 0xFF ? code : std::nullopt;
		}
		if (first == 'F') {
			const auto number = Ini::ParseInt(a_text.substr(1));
			return number && *number >= 1 && *number <= 12 ? std::optional(0x70 + *number - 1) : std::nullopt;
		}
		return std::nullopt;
	}
}

Settings Settings::Load(const std::filesystem::path& a_path)
{
	Settings settings;
	Ini::ForEach(a_path, [&](std::string_view a_name, std::string_view a_value) {
		if (a_name == "sLockKey") {
			settings.lockKey = ParseKey(a_value).value_or(settings.lockKey);
		} else if (a_name == "sMarker") {
			settings.marker = a_value.empty() ? "" : std::string(a_value) + ' ';
		}
	});
	return settings;
}
