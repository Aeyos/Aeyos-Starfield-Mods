#pragma once

#include <cstdint>
#include <filesystem>

struct Settings
{
	std::uint32_t         intervalMinutes{ 2 };    // play time between rolling saves, at least 1
	std::uint32_t         keepAutosaves{ 10 };     // rolling saves kept per character, at least 1
	std::uint32_t         milestoneMinutes{ 60 };  // play time between kept saves, 0 for none
	std::filesystem::path saveFolder;              // empty: find the game's save folder

	// Missing files and invalid values fall back to the defaults above.
	[[nodiscard]] static Settings Load(const std::filesystem::path& a_path);
};
