#include "Settings.h"

#include "Ini.h"

#include <string_view>

Settings Settings::Load(const std::filesystem::path& a_path)
{
	Settings   settings;
	const auto number = [](std::string_view a_value, int a_min, std::uint32_t a_default) {
		const auto value = Ini::ParseInt(a_value);
		return value && *value >= a_min ? static_cast<std::uint32_t>(*value) : a_default;
	};

	Ini::ForEach(a_path, [&](std::string_view a_name, std::string_view a_value) {
		if (a_name == "iIntervalMinutes") {
			settings.intervalMinutes = number(a_value, 1, settings.intervalMinutes);
		} else if (a_name == "iKeepAutosaves") {
			settings.keepAutosaves = number(a_value, 1, settings.keepAutosaves);
		} else if (a_name == "iMilestoneMinutes") {
			settings.milestoneMinutes = number(a_value, 0, settings.milestoneMinutes);
		} else if (a_name == "sSaveFolder") {
			settings.saveFolder = std::filesystem::path(std::u8string(a_value.begin(), a_value.end()));
		}
	});
	return settings;
}
