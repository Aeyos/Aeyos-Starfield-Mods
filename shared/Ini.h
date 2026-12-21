#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string_view>

// Reads the plugins' .ini files: "name=value" lines, ';' starts a comment line, sections are ignored.
namespace Ini
{
	using Handler = std::function<void(std::string_view a_name, std::string_view a_value)>;

	// Calls a_handler for every setting, with name and value trimmed. A missing file calls nothing.
	void ForEach(const std::filesystem::path& a_path, const Handler& a_handler);

	[[nodiscard]] std::string_view   Trim(std::string_view a_text);
	[[nodiscard]] std::optional<int> ParseInt(std::string_view a_text, int a_base = 10);

	// 1/0, true/false, yes/no, on/off, in any case.
	[[nodiscard]] std::optional<bool> ParseBool(std::string_view a_text);
}
