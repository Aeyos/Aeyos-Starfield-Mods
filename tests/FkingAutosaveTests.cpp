// Offline tests for the parts of F-king AUTOSAVE! that do not need the game.
// Run with: xmake build FkingAutosaveTests && xmake run FkingAutosaveTests
#include "SaveNames.h"
#include "Schedule.h"
#include "Settings.h"

#include <cstdio>
#include <fstream>
#include <set>

namespace
{
	int g_failures = 0;

#define CHECK(expr) ((expr) ? void() : (++g_failures, void(std::printf("FAILED line %d: %s\n", __LINE__, #expr))))

	constexpr std::uint64_t kMinute = 60'000;
	constexpr std::uint64_t kHour = 60 * kMinute;

	void TestNames()
	{
		using namespace SaveNames;

		CHECK(FormatPlayTime(0) == "0h00m00s");
		CHECK(FormatPlayTime(kHour) == "1h00m00s");
		CHECK(FormatPlayTime(3'723'999) == "1h02m03s");
		CHECK(FormatPlayTime(123 * kHour + 59 * kMinute + 59'000) == "123h59m59s");

		CHECK(Clean("Atlantis", 60) == "Atlantis");
		CHECK(Clean("New Atlantis: The Well", 60) == "New Atlantis_ The Well");
		CHECK(Clean("a<b>c\"d/e\\f|g?h*i", 60) == "a_b_c_d_e_f_g_h_i");
		CHECK(Clean("\xC3\x89lena", 60) == "_lena");  // one '_' for the two bytes of the accented letter
		CHECK(Clean("  Kreet. ", 60) == "Kreet");
		CHECK(Clean("...", 60).empty() && Clean("\xC3\x89", 60).empty() && Clean("", 60).empty());
		CHECK(Clean("Very long place name", 9) == "Very long");
		CHECK(Clean("Very long place name", 10) == "Very long");  // the cut-off space is dropped

		CHECK(Milestone({ "Aeyos", 10, kHour, "Atlantis" }) == "FAS - Aeyos (10) - 1h00m00s - Atlantis");
		CHECK(Milestone({ "Aeyos", 13, 2 * kHour, "Kreet" }) == "FAS - Aeyos (13) - 2h00m00s - Kreet");
		CHECK(Autosave({ "Aeyos", 10, 3'723'000, "Atlantis" }) == "FAS Auto - Aeyos (10) - 1h02m03s - Atlantis");
		CHECK(Autosave({ "Aeyos", 10, kHour, "" }) == "FAS Auto - Aeyos (10) - 1h00m00s");
		CHECK(Autosave({ "", 1, 0, "Lodge" }) == "FAS Auto - Unknown (1) - 0h00m00s - Lodge");

		// Rolling saves of one character never match another character or a milestone.
		const auto prefix = AutosavePrefix("Aeyos");
		CHECK(Autosave({ "Aeyos", 10, kHour, "Atlantis" }).starts_with(prefix));
		CHECK(!Autosave({ "Aeyos 2", 10, kHour, "Atlantis" }).starts_with(prefix));
		CHECK(!Milestone({ "Aeyos", 10, kHour, "Atlantis" }).starts_with(prefix));
		CHECK(AutosavePrefix("") == "FAS Auto - Unknown (");

		std::set<std::string> taken{ "FAS - A", "FAS - A (2)" };
		const auto            isTaken = [&](const std::string& a_name) { return taken.contains(a_name); };
		CHECK(MakeUnique("FAS - A", isTaken) == "FAS - A (3)");
		CHECK(MakeUnique("FAS - B", isTaken) == "FAS - B");
	}

	void TestDeletion()
	{
		using SaveNames::File;
		const std::string prefix = "FAS Auto - Aeyos (";

		std::vector<File> files;
		for (int i = 0; i < 12; ++i) {
			files.push_back({ prefix + "10) - " + std::to_string(i), i });
		}
		files.push_back({ "FAS Auto - Other (3) - 0", -5 });         // another character
		files.push_back({ "FAS - Aeyos (10) - 1h00m00s", -5 });      // a milestone
		files.push_back({ "Save7_44F5255EM456C656E61_000843", -5 });  // the game's own

		const auto doomed = SaveNames::ToDelete(files, prefix, 10);
		CHECK(doomed.size() == 2);
		CHECK(std::ranges::find(doomed, prefix + "10) - 0") != doomed.end());
		CHECK(std::ranges::find(doomed, prefix + "10) - 1") != doomed.end());

		CHECK(SaveNames::ToDelete(files, prefix, 12).empty());
		CHECK(SaveNames::ToDelete(files, prefix, 1).size() == 11);
		CHECK(SaveNames::ToDelete({}, prefix, 10).empty());
	}

	// Plays from a_from to a_to in 250 ms steps, like the plugin, without writing any save.
	// Returns what Update said last, at a_to.
	Schedule::Kind Play(Schedule& a_schedule, std::uint64_t a_from, std::uint64_t a_to)
	{
		auto due = Schedule::Kind::kNone;
		for (auto t = a_from; t <= a_to; t += 250) {
			due = a_schedule.Update(t);
		}
		return due;
	}

	// Plays and writes every autosave as soon as it is due. Stops at the first milestone.
	Schedule::Kind PlaySaving(Schedule& a_schedule, std::uint64_t a_from, std::uint64_t a_to)
	{
		auto due = Schedule::Kind::kNone;
		for (auto t = a_from; t <= a_to; t += 250) {
			due = a_schedule.Update(t);
			if (due == Schedule::Kind::kMilestone) {
				break;
			}
			if (due == Schedule::Kind::kAutosave) {
				a_schedule.Saved(due, t, a_schedule.Generation());
			}
		}
		return due;
	}

	void TestSchedule()
	{
		using Kind = Schedule::Kind;

		// A new game: nothing at first, an autosave after 2 minutes, then every 2 minutes after it is written.
		Schedule schedule(2 * kMinute, kHour);
		CHECK(Play(schedule, 0, 2 * kMinute - 250) == Kind::kNone);
		CHECK(schedule.Update(2 * kMinute) == Kind::kAutosave);
		CHECK(Play(schedule, 2 * kMinute, 2 * kMinute + 500) == Kind::kAutosave);  // still due until written
		schedule.Saved(Kind::kAutosave, 2 * kMinute + 500, schedule.Generation());
		CHECK(Play(schedule, 2 * kMinute + 500, 4 * kMinute + 250) == Kind::kNone);
		CHECK(schedule.Update(4 * kMinute + 500) == Kind::kAutosave);

		// The hour mark wins over an autosave and is named after the exact hour.
		Schedule hourly(2 * kMinute, kHour);
		CHECK(PlaySaving(hourly, 0, kHour - 250) != Kind::kMilestone);
		const std::uint64_t mark = kHour + 250;
		CHECK(Play(hourly, kHour, mark) == Kind::kMilestone);
		CHECK(hourly.MilestoneMs(mark) == kHour);
		hourly.Saved(Kind::kMilestone, mark, hourly.Generation());
		CHECK(Play(hourly, mark, mark + 2 * kMinute - 250) == Kind::kNone);  // a milestone counts as an autosave too
		CHECK(hourly.Update(mark + 2 * kMinute) == Kind::kAutosave);
		CHECK(PlaySaving(hourly, mark + 2 * kMinute, 2 * kHour + 250) == Kind::kMilestone);
		CHECK(hourly.MilestoneMs(2 * kHour + 250) == 2 * kHour);

		// Loading a game at 5h30 starts over: no save at once, the next milestone is at 6h.
		Schedule loaded(2 * kMinute, kHour);
		CHECK(Play(loaded, 0, 10 * kMinute) == Kind::kAutosave);
		const auto before = loaded.Generation();
		const auto load = 5 * kHour + 30 * kMinute;
		CHECK(loaded.Update(load) == Kind::kNone);
		CHECK(loaded.Generation() != before);
		CHECK(Play(loaded, load, load + 2 * kMinute - 250) == Kind::kNone);

		// A save requested before the load does not move the new game's schedule.
		loaded.Saved(Kind::kAutosave, 10 * kMinute, before);
		CHECK(loaded.Update(load + 2 * kMinute) == Kind::kAutosave);
		CHECK(PlaySaving(loaded, load + 2 * kMinute, 6 * kHour) == Kind::kMilestone);

		// Loading an older save repeats its hour mark: the caller gives it a new name.
		Schedule earlier(2 * kMinute, kHour);
		CHECK(PlaySaving(earlier, kHour - kMinute, kHour + 30 * kMinute) == Kind::kMilestone);
		earlier.Saved(Kind::kMilestone, kHour, earlier.Generation());
		CHECK(earlier.Update(50 * kMinute) == Kind::kNone);  // went back in time
		CHECK(PlaySaving(earlier, 50 * kMinute, kHour) == Kind::kMilestone);

		// Milestones off.
		Schedule none(2 * kMinute, 0);
		CHECK(Play(none, 0, 2 * kMinute - 250) == Kind::kNone);
		CHECK(none.Update(2 * kMinute) == Kind::kAutosave);
		CHECK(PlaySaving(none, 2 * kMinute, 3 * kHour) == Kind::kAutosave);
	}

	void Write(const std::filesystem::path& a_path, const std::string& a_text)
	{
		std::ofstream(a_path, std::ios::binary) << a_text;
	}

	void TestSettings(const std::filesystem::path& a_dir, const char* a_shippedIni)
	{
		const auto path = a_dir / "settings.ini";
		const auto missing = Settings::Load(a_dir / "none.ini");
		CHECK(missing.intervalMinutes == 2 && missing.keepAutosaves == 10 && missing.milestoneMinutes == 60 && missing.saveFolder.empty());

		Write(path, "[General]\r\niIntervalMinutes = 5\r\niKeepAutosaves=3\r\niMilestoneMinutes=0\r\nsSaveFolder=D:\\Saves\r\n");
		const auto custom = Settings::Load(path);
		CHECK(custom.intervalMinutes == 5 && custom.keepAutosaves == 3 && custom.milestoneMinutes == 0);
		CHECK(custom.saveFolder == std::filesystem::path("D:\\Saves"));

		Write(path, "iIntervalMinutes=0\niKeepAutosaves=-1\niMilestoneMinutes=abc\n;iIntervalMinutes=7\n");
		const auto invalid = Settings::Load(path);
		CHECK(invalid.intervalMinutes == 2 && invalid.keepAutosaves == 10 && invalid.milestoneMinutes == 60);

		const auto shipped = Settings::Load(a_shippedIni);
		CHECK(std::filesystem::exists(a_shippedIni));
		CHECK(shipped.intervalMinutes == 2 && shipped.keepAutosaves == 10 && shipped.milestoneMinutes == 60 && shipped.saveFolder.empty());
	}
}

int main(int a_argc, char** a_argv)
{
	const auto dir = std::filesystem::temp_directory_path() / "FkingAutosaveTests";
	std::filesystem::remove_all(dir);
	std::filesystem::create_directories(dir);
	TestNames();
	TestDeletion();
	TestSchedule();
	TestSettings(dir, a_argc > 1 ? a_argv[1] : "mods/FkingAutosave/FkingAutosave.ini");
	std::filesystem::remove_all(dir);
	std::printf(g_failures ? "%d check(s) failed\n" : "All tests passed\n", g_failures);
	return g_failures != 0;
}
