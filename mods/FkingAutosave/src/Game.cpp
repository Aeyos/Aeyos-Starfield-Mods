#include "Game.h"

#include "Ini.h"

#include "REX/W32/OLE32.h"
#include "REX/W32/SHELL32.h"

#include <array>
#include <memory>
#include <vector>

#include <Windows.h>

namespace
{
	// --- Play time --------------------------------------------------------
	// The game keeps it in the player, as the condition function GetRealHoursPassed reads it:
	// milliseconds so far, plus the time since the last update unless counting is paused.
	constexpr std::ptrdiff_t kPlayTimeLastTick = 0xE80;  // GetTickCount64 at the last update
	constexpr std::ptrdiff_t kPlayTimeTotal = 0xE88;     // milliseconds up to that update
	constexpr std::ptrdiff_t kPlayTimeFlags = 0x112E;    // bit 2: not counting
	constexpr std::uint8_t   kPlayTimePaused = 0x2;

	// --- Names -------------------------------------------------------------
	// Where TESFullName sits, from the game's RTTI. The player's name is on the player's base NPC.
	constexpr std::ptrdiff_t kBaseObject = 0x98;         // TESObjectREFR::data.objectReference
	constexpr std::ptrdiff_t kNPCFullName = 0x1D0;       // TESNPC -> TESFullName
	constexpr std::ptrdiff_t kLocationFullName = 0x38;   // BGSLocation -> TESFullName

	// --- Condition functions ------------------------------------------------
	// The game's own GetLevel and GetDead. Both read only the subject reference from their
	// first argument and write the answer to the last.
	constexpr REL::ID kGetLevel{ 65119 };
	constexpr REL::ID kGetDead{ 65062 };

	// --- The SaveGame console command --------------------------------------
	// Its handler reads a file name and four optional numbers through Script::ParseParameters,
	// then queues the save for the game to write.
	constexpr REL::ID        kSaveGameHandler{ 66853 };
	constexpr std::ptrdiff_t kScriptFlags = 0x20;    // ParseParameters only stores strings ...
	constexpr std::uint32_t  kScriptExecuting = 0x8;  // ... while this bit is set
	constexpr std::size_t    kMaxSaveName = 200;      // the handler copies the name into a fixed buffer

	RE::SCRIPT_FUNCTION* g_saveGame = nullptr;

	template <class T>
	[[nodiscard]] T Read(const void* a_object, std::ptrdiff_t a_offset)
	{
		return *reinterpret_cast<const volatile T*>(static_cast<const std::byte*>(a_object) + a_offset);
	}

	[[nodiscard]] float RunCondition(REL::ID a_id, RE::TESObjectREFR* a_subject)
	{
		struct Params
		{
			RE::TESObjectREFR* subject;
			std::byte          rest[0x60];
		};
		using Condition = bool (*)(Params*, void*, void*, float*);

		Params  params{ a_subject, {} };
		float   result = 0.0f;
		const REL::Relocation<Condition> condition{ a_id };
		condition(&params, nullptr, nullptr, &result);
		return result;
	}

	[[nodiscard]] std::string FullName(const RE::TESForm* a_form, std::ptrdiff_t a_offset)
	{
		const auto fullName = reinterpret_cast<const RE::TESFullName*>(reinterpret_cast<const std::byte*>(a_form) + a_offset);
		const auto name = fullName->GetFullName();
		return name ? std::string(name) : std::string();
	}

	[[nodiscard]] bool AnyMenuOpen(std::initializer_list<const char*> a_menus)
	{
		const auto ui = RE::UI::GetSingleton();
		if (!ui) {
			return true;
		}
		return std::ranges::any_of(a_menus, [&](const char* a_menu) { return ui->IsMenuOpen(a_menu); });
	}
}

namespace Game
{
	bool Init()
	{
		g_saveGame = RE::Script::LocateConsoleCommand("SaveGame");
		if (!g_saveGame) {
			REX::ERROR("The SaveGame console command was not found");
			return false;
		}

		const REL::Relocation<std::uintptr_t> expected{ kSaveGameHandler };
		const auto handler = reinterpret_cast<std::uintptr_t>(g_saveGame->executeFunction);
		const bool known = handler == expected.address() &&
		                   g_saveGame->numParams == 5 &&
		                   g_saveGame->params &&
		                   g_saveGame->params[0].paramType == 0;  // a string
		if (!known) {
			REX::ERROR("The SaveGame console command is not the one this plugin was made for");
			g_saveGame = nullptr;
			return false;
		}
		return true;
	}

	std::optional<std::uint64_t> PlayTimeMs()
	{
		const auto player = RE::PlayerCharacter::GetSingleton();
		if (!player) {
			return std::nullopt;
		}

		auto       total = Read<std::uint64_t>(player, kPlayTimeTotal);
		const auto last = Read<std::uint64_t>(player, kPlayTimeLastTick);
		const auto now = ::GetTickCount64();
		if (!(Read<std::uint8_t>(player, kPlayTimeFlags) & kPlayTimePaused) && last != 0 && now > last) {
			total += now - last;
		}
		return total;
	}

	bool InGame()
	{
		return RE::PlayerCharacter::GetSingleton() && !AnyMenuOpen({ "MainMenu", "LoadingMenu" });
	}

	bool CanSave()
	{
		if (!InGame() || AnyMenuOpen({ "ChargenMenu", "CreditsMenu", "FaderMenu" })) {
			return false;
		}
		return RunCondition(kGetDead, RE::PlayerCharacter::GetSingleton()) == 0.0f;
	}

	std::string CharacterName()
	{
		const auto player = RE::PlayerCharacter::GetSingleton();
		const auto base = player ? Read<RE::TESForm*>(player, kBaseObject) : nullptr;
		return base && base->GetFormType() == RE::FormType::kNPC_ ? FullName(base, kNPCFullName) : std::string();
	}

	std::uint32_t Level()
	{
		const auto player = RE::PlayerCharacter::GetSingleton();
		return player ? static_cast<std::uint32_t>(RunCondition(kGetLevel, player)) : 0;
	}

	std::string LocationName()
	{
		const auto player = RE::PlayerCharacter::GetSingleton();
		const auto location = player ? player->GetCurrentLocation() : nullptr;
		return location && location->GetFormType() == RE::FormType::kLCTN ? FullName(location, kLocationFullName) : std::string();
	}

	bool RequestSave(std::string_view a_name)
	{
		if (!g_saveGame || a_name.empty() || a_name.size() > kMaxSaveName) {
			return false;
		}

		// Compiled script data: the number of arguments, then each string as its length and its characters.
		std::vector<char> data;
		const auto        put16 = [&](std::uint16_t a_value) {
            data.push_back(static_cast<char>(a_value & 0xFF));
            data.push_back(static_cast<char>(a_value >> 8));
		};
		put16(1);
		put16(static_cast<std::uint16_t>(a_name.size()));
		data.insert(data.end(), a_name.begin(), a_name.end());

		alignas(16) std::array<std::byte, 0x100> script{};
		*reinterpret_cast<std::uint32_t*>(script.data() + kScriptFlags) = kScriptExecuting;

		float         result = 0.0f;
		std::uint32_t offset = 0;
		return g_saveGame->executeFunction(g_saveGame->params, data.data(), nullptr, nullptr,
			reinterpret_cast<RE::Script*>(script.data()), nullptr, &result, &offset);
	}

	std::optional<std::filesystem::path> FindSaveFolder()
	{
		wchar_t*   buffer = nullptr;
		const auto result = REX::W32::SHGetKnownFolderPath(REX::W32::FOLDERID_Documents, REX::W32::KF_FLAG_DEFAULT, nullptr, &buffer);
		const std::unique_ptr<wchar_t[], decltype(&REX::W32::CoTaskMemFree)> documents(buffer, REX::W32::CoTaskMemFree);
		if (result != 0 || !documents) {
			return std::nullopt;
		}

		const auto  gameFolder = std::filesystem::path(documents.get()) / "My Games" / "Starfield";
		std::string saves = "Saves";
		Ini::ForEach(gameFolder / "StarfieldCustom.ini", [&](std::string_view a_name, std::string_view a_value) {
			if (a_name == "sLocalSavePath" && !a_value.empty()) {
				saves = a_value;
			}
		});
		return gameFolder / std::filesystem::path(std::u8string(saves.begin(), saves.end()));
	}
}
