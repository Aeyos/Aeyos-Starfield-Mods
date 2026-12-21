#pragma once

#include <filesystem>
#include <string>

struct Settings
{
	int         lockKey{ 'F' };      // Windows virtual-key code
	std::string marker{ "[L] " };  // prefix for locked rows, empty to disable

	// Missing files and invalid values fall back to the defaults above.
	[[nodiscard]] static Settings Load(const std::filesystem::path& a_path);
};
