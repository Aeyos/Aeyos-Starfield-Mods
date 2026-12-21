#include "Ini.h"

#include <cctype>
#include <charconv>
#include <fstream>
#include <string>

namespace
{
	[[nodiscard]] bool EqualsNoCase(std::string_view a_lhs, std::string_view a_rhs)
	{
		if (a_lhs.size() != a_rhs.size()) {
			return false;
		}
		for (std::size_t i = 0; i < a_lhs.size(); ++i) {
			if (std::tolower(static_cast<unsigned char>(a_lhs[i])) != std::tolower(static_cast<unsigned char>(a_rhs[i]))) {
				return false;
			}
		}
		return true;
	}
}

namespace Ini
{
	void ForEach(const std::filesystem::path& a_path, const Handler& a_handler)
	{
		std::ifstream in(a_path);
		for (std::string line; std::getline(in, line);) {
			const auto text = Trim(line);
			const auto split = text.find('=');
			if (text.empty() || text.front() == ';' || split == std::string_view::npos) {
				continue;
			}
			a_handler(Trim(text.substr(0, split)), Trim(text.substr(split + 1)));
		}
	}

	std::string_view Trim(std::string_view a_text)
	{
		const auto first = a_text.find_first_not_of(" \t\r");
		if (first == std::string_view::npos) {
			return {};
		}
		return a_text.substr(first, a_text.find_last_not_of(" \t\r") - first + 1);
	}

	std::optional<int> ParseInt(std::string_view a_text, int a_base)
	{
		int        value = 0;
		const auto last = a_text.data() + a_text.size();
		const auto [end, error] = std::from_chars(a_text.data(), last, value, a_base);
		return !a_text.empty() && error == std::errc{} && end == last ? std::optional(value) : std::nullopt;
	}

	std::optional<bool> ParseBool(std::string_view a_text)
	{
		for (const auto yes : { "1", "true", "yes", "on" }) {
			if (EqualsNoCase(a_text, yes)) {
				return true;
			}
		}
		for (const auto no : { "0", "false", "no", "off" }) {
			if (EqualsNoCase(a_text, no)) {
				return false;
			}
		}
		return std::nullopt;
	}
}
