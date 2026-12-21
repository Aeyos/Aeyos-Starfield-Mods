#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

// File names of the saves this mod writes, and which of them to delete. Needs no game.
namespace SaveNames
{
	struct Details
	{
		std::string   character;
		std::uint32_t level{ 0 };
		std::uint64_t playTimeMs{ 0 };
		std::string   location;  // may be empty
	};

	// 3723000 ms -> "1h02m03s". Hours keep counting past 99.
	[[nodiscard]] std::string FormatPlayTime(std::uint64_t a_ms);

	// Keeps printable ASCII that Windows allows in a file name, at most a_maxLength characters.
	// Other characters become '_'. Returns "" if only spaces, dots or underscores would be left.
	[[nodiscard]] std::string Clean(std::string_view a_text, std::size_t a_maxLength);

	// "FAS Auto - Aeyos (10) - 1h02m03s - Atlantis": the rolling saves.
	[[nodiscard]] std::string Autosave(const Details& a_details);

	// "FAS - Aeyos (10) - 1h00m00s - Atlantis": the saves that are kept forever.
	[[nodiscard]] std::string Milestone(const Details& a_details);

	// Every rolling save of a character starts with this, and nothing else does.
	[[nodiscard]] std::string AutosavePrefix(std::string_view a_character);

	// a_name, or a_name with " (2)", " (3)"... appended when a_taken says the name is used.
	[[nodiscard]] std::string MakeUnique(const std::string& a_name, const std::function<bool(const std::string&)>& a_taken);

	struct File
	{
		std::string  name;  // without the .sfs extension
		std::int64_t time;  // when it was written, larger is newer
	};

	// The rolling saves to delete so that only the a_keep newest ones that start with a_prefix are left.
	[[nodiscard]] std::vector<std::string> ToDelete(std::vector<File> a_files, std::string_view a_prefix, std::size_t a_keep);
}
