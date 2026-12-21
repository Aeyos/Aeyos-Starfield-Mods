#pragma once

// What this plugin reads from and asks of the game.
// Every address and offset here was checked against the Starfield 1.16.244 executable.
namespace Game
{
	// Finds the game's SaveGame console command and checks it is the one this plugin knows.
	// Call once the game has started (SFSE kPostDataLoad). Returns false if saving cannot work.
	[[nodiscard]] bool Init();

	// The play time the game shows for a save, or nothing without a player.
	[[nodiscard]] std::optional<std::uint64_t> PlayTimeMs();

	// A game is loaded and running: not the main menu or a loading screen.
	[[nodiscard]] bool InGame();

	// InGame, and nothing that makes a save a bad idea: character creation, the credits,
	// a fade between places, or a dead player.
	[[nodiscard]] bool CanSave();

	[[nodiscard]] std::string   CharacterName();
	[[nodiscard]] std::uint32_t Level();
	[[nodiscard]] std::string   LocationName();  // empty if unknown

	// Asks the game to save to <a_name>.sfs, like the console command "save". The game writes
	// the file a moment later. Returns false if the request was not accepted.
	[[nodiscard]] bool RequestSave(std::string_view a_name);

	// Documents\My Games\Starfield\<sLocalSavePath from StarfieldCustom.ini, or Saves>.
	[[nodiscard]] std::optional<std::filesystem::path> FindSaveFolder();
}
