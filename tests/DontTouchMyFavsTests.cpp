// Offline tests for the parts of Dont Touch My Favs that do not need the game.
// Run with: xmake build tests && xmake run tests
#include "Allowance.h"
#include "LockStore.h"
#include "Settings.h"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace
{
	int g_failures = 0;

#define CHECK(expr) ((expr) ? void() : (++g_failures, void(std::printf("FAILED line %d: %s\n", __LINE__, #expr))))

	std::uint32_t g_modIndex = 5;  // where "Mod.esm" currently sits in the load order
	bool          g_modLoaded = true;

	std::string ToKey(std::uint32_t a_form)
	{
		char text[32];
		std::snprintf(text, sizeof(text), "%s|%06X", (a_form >> 24) == 0 ? "Starfield.esm" : "Mod.esm", a_form & 0xFFFFFF);
		return text;
	}

	std::optional<std::uint32_t> ToForm(std::string_view a_key)
	{
		const std::string key(a_key);
		const auto        local = static_cast<std::uint32_t>(std::stoul(key.substr(key.find('|') + 1), nullptr, 16));
		if (key.starts_with("Starfield.esm|")) {
			return local;
		}
		return g_modLoaded ? std::optional((g_modIndex << 24) | local) : std::nullopt;
	}

	std::string ReadAll(const std::filesystem::path& a_path)
	{
		std::stringstream text;
		text << std::ifstream(a_path).rdbuf();
		return text.str();
	}

	void Write(const std::filesystem::path& a_path, std::string_view a_text)
	{
		std::ofstream(a_path, std::ios::binary) << a_text;
	}

	void TestLocks(const std::filesystem::path& a_dir)
	{
		constexpr auto kNone = LockStore::kNone;
		constexpr auto kAll = LockStore::kAll;
		const auto     path = a_dir / "locks.txt";
		{
			LockStore store;
			store.Load(path, ToKey, ToForm);  // no file yet
			CHECK(store.Size() == 0 && store.GetKeep(0x1234) == kNone);
			store.Set(0x1234, kAll, false);
			store.Set(0x05000ABC, 20, false);
			CHECK(store.GetKeep(0x1234) == kAll && store.GetKeep(0x05000ABC) == 20);
			CHECK(!store.HasResource());
			store.Set(0x5678, 7, true);
			CHECK(store.HasResource() && store.Saved());
		}
		g_modIndex = 9;  // load order changed
		{
			LockStore store;
			store.Load(path, ToKey, ToForm);
			CHECK(store.Size() == 3 && store.HasResource());
			CHECK(store.GetKeep(0x1234) == kAll && store.GetKeep(0x5678) == 7);
			CHECK(store.GetKeep(0x09000ABC) == 20 && store.GetKeep(0x05000ABC) == kNone);
			store.Set(0x5678, kNone, true);
			CHECK(!store.HasResource() && store.GetKeep(0x5678) == kNone);
		}
		g_modLoaded = false;  // plugin disabled: its entry has to survive a save
		{
			LockStore store;
			store.Load(path, ToKey, ToForm);
			CHECK(store.Size() == 1);
			store.Set(0x1234, kNone, false);
			CHECK(store.Saved());
		}
		CHECK(ReadAll(path).find("Mod.esm|000ABC|min=20\n") != std::string::npos);
		CHECK(ReadAll(path).find("Starfield.esm") == std::string::npos);

		// A file written by 2.0.0, and minimums that make no sense.
		Write(path, "# x\r\nStarfield.esm|2B559C\r\nStarfield.esm|000001|resource\nStarfield.esm|000002|min=0\nStarfield.esm|000003|min=x|resource\n");
		LockStore old;
		old.Load(path, ToKey, ToForm);
		CHECK(old.Size() == 4 && old.HasResource());
		CHECK(old.GetKeep(0x2B559C) == kAll && old.GetKeep(1) == kAll && old.GetKeep(2) == kAll && old.GetKeep(3) == kAll);

		LockStore store;
		store.Load(a_dir / "missing" / "locks.txt", ToKey, ToForm);
		store.Set(0x1, kAll, false);
		CHECK(!store.Saved());
	}

	void TestAllowance()
	{
		using namespace std::chrono_literals;
		const auto now = Allowance::Clock::now();
		Allowance  allowance;
		CHECK(allowance.Take(1, LockStore::kNone, 5, 5, now) == 5);
		CHECK(allowance.Take(1, LockStore::kAll, 500, 1, now) == 0);
		CHECK(allowance.Take(2, 20, 35, 35, now) == 15);        // all: only the excess
		CHECK(allowance.Take(2, 20, 35, 5, now + 10ms) == 0);   // second stack in the same go
		CHECK(allowance.Take(2, 20, 20, 1, now + 20ms) == 0);   // at the minimum
		CHECK(allowance.Take(2, 20, 12, 1, now + 30ms) == 0);   // below it
		CHECK(allowance.Take(3, 20, 35, 10, now) == 10);
		CHECK(allowance.Take(3, 20, 35, 10, now + 10ms) == 5);  // 10 of 15 already granted
		CHECK(allowance.Take(3, 20, 35, 10, now + 1s) == 10);   // the earlier ones never left
		CHECK(allowance.Take(3, 20, 25, 10, now + 1010ms) == 5);
	}

	void TestSettings(const std::filesystem::path& a_dir, const char* a_shippedIni)
	{
		const auto path = a_dir / "test.ini";
		const auto key = [&](std::string_view a_value) {
			Write(path, "[General]\r\nsLockKey = " + std::string(a_value) + "\r\n");
			return Settings::Load(path).lockKey;
		};
		CHECK(Settings::Load(a_dir / "none.ini").lockKey == 'F');
		CHECK(key("l") == 'L' && key("7") == '7' && key("F") == 'F');
		CHECK(key("F1") == 0x70 && key("F12") == 0x7B && key("0x2D") == 0x2D);
		CHECK(key("") == 'F' && key("F13") == 'F' && key("0x") == 'F' && key("0xFFF") == 'F' && key("Insert") == 'F');

		Write(path, "sMarker=*\n;sMarker=no\n");
		CHECK(Settings::Load(path).marker == "* ");
		Write(path, "sMarker=\n");
		CHECK(Settings::Load(path).marker.empty());

		const auto shipped = Settings::Load(a_shippedIni);
		CHECK(std::filesystem::exists(a_shippedIni) && shipped.lockKey == 'F' && shipped.marker == "[L] ");
	}
}

int main(int a_argc, char** a_argv)
{
	const auto dir = std::filesystem::temp_directory_path() / "DontTouchMyFavsTests";
	std::filesystem::remove_all(dir);
	std::filesystem::create_directories(dir);
	TestLocks(dir);
	TestAllowance();
	TestSettings(dir, a_argc > 1 ? a_argv[1] : "mods/DontTouchMyFavs/DontTouchMyFavs.ini");
	std::filesystem::remove_all(dir);
	std::printf(g_failures ? "%d check(s) failed\n" : "All tests passed\n", g_failures);
	return g_failures != 0;
}
