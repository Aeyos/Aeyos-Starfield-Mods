#include "Autosaver.h"

#include "Game.h"
#include "SaveNames.h"
#include "Schedule.h"

#include <memory>
#include <system_error>

#include <Windows.h>

namespace
{
	constexpr std::uint64_t kCheckEveryMs = 250;     // real time between checks, the task runs every frame
	constexpr std::uint64_t kSaveTimeoutMs = 60'000;  // a save that has not appeared by then failed
	constexpr std::uint64_t kRetryAfterMs = 30'000;   // wait after a failed save

	// For the log: path::string() throws on characters the code page lacks.
	[[nodiscard]] std::string ToText(const std::filesystem::path& a_path)
	{
		const auto text = a_path.u8string();
		return { text.begin(), text.end() };
	}

	struct Pending
	{
		Schedule::Kind kind;
		std::string    name;
		std::string    prefix;  // of this character's rolling saves
		std::uint64_t  playTimeMs;
		std::uint32_t  generation;
		std::uint64_t  requestedAt;
	};

	class Saver
	{
	public:
		Saver(const Settings& a_settings, std::optional<std::filesystem::path> a_folder) :
			_settings(a_settings),
			_folder(std::move(a_folder)),
			_schedule(a_settings.intervalMinutes * 60'000ull, a_settings.milestoneMinutes * 60'000ull)
		{}

		void Tick()
		{
			const auto now = ::GetTickCount64();
			if (now - _lastCheck < kCheckEveryMs) {
				return;
			}
			_lastCheck = now;

			const auto playTime = Game::InGame() ? Game::PlayTimeMs() : std::nullopt;
			if (!playTime) {
				return;
			}

			const auto due = _schedule.Update(*playTime);
			if (_pending) {
				CheckPending(now);
			} else if (due != Schedule::Kind::kNone && now >= _retryAt && Game::CanSave()) {
				Request(due, *playTime, now);
			}
		}

	private:
		[[nodiscard]] std::filesystem::path FileOf(const std::string& a_name) const
		{
			return *_folder / std::filesystem::path(std::u8string(a_name.begin(), a_name.end()) + u8".sfs");
		}

		[[nodiscard]] bool Exists(const std::string& a_name) const
		{
			std::error_code error;
			return _folder && std::filesystem::exists(FileOf(a_name), error);
		}

		void Request(Schedule::Kind a_kind, std::uint64_t a_playTimeMs, std::uint64_t a_now)
		{
			const bool milestone = a_kind == Schedule::Kind::kMilestone;

			SaveNames::Details details{
				.character = Game::CharacterName(),
				.level = Game::Level(),
				.playTimeMs = milestone ? _schedule.MilestoneMs(a_playTimeMs) : a_playTimeMs,
				.location = Game::LocationName()
			};
			const auto base = milestone ? SaveNames::Milestone(details) : SaveNames::Autosave(details);
			const auto name = SaveNames::MakeUnique(base, [&](const std::string& a_name) { return Exists(a_name); });

			if (!Game::RequestSave(name)) {
				REX::WARN("The game did not accept saving {}", name);
				_retryAt = a_now + kRetryAfterMs;
				return;
			}

			REX::INFO("Saving {}", name);
			_pending = Pending{ a_kind, name, SaveNames::AutosavePrefix(details.character), a_playTimeMs, _schedule.Generation(), a_now };
		}

		void CheckPending(std::uint64_t a_now)
		{
			if (!_folder) {  // cannot see the file, so take the game's word for it
				Finish();
				return;
			}
			if (Exists(_pending->name)) {
				Finish();
				return;
			}
			if (a_now - _pending->requestedAt > kSaveTimeoutMs) {
				REX::WARN("{} was not written, will try again", _pending->name);
				_pending.reset();
				_retryAt = a_now + kRetryAfterMs;
			}
		}

		void Finish()
		{
			_schedule.Saved(_pending->kind, _pending->playTimeMs, _pending->generation);
			if (_pending->kind == Schedule::Kind::kAutosave) {
				Prune(_pending->prefix);
			}
			_pending.reset();
		}

		// Deletes this character's oldest rolling saves. Nothing else matches the prefix.
		void Prune(const std::string& a_prefix)
		{
			if (!_folder) {
				return;
			}

			std::vector<SaveNames::File> files;
			std::error_code              error;
			for (const auto& entry : std::filesystem::directory_iterator(*_folder, error)) {
				const auto& path = entry.path();
				if (path.extension() != ".sfs" || !entry.is_regular_file(error)) {
					continue;
				}
				const auto stem = path.stem().u8string();
				files.push_back({ std::string(stem.begin(), stem.end()), entry.last_write_time(error).time_since_epoch().count() });
			}

			for (const auto& name : SaveNames::ToDelete(std::move(files), a_prefix, _settings.keepAutosaves)) {
				if (std::filesystem::remove(FileOf(name), error)) {
					REX::INFO("Deleted {}", name);
				} else {
					REX::WARN("Could not delete {}", name);
				}
			}
		}

		Settings                             _settings;
		std::optional<std::filesystem::path> _folder;
		Schedule                             _schedule;
		std::optional<Pending>               _pending;
		std::uint64_t                        _lastCheck{ 0 };
		std::uint64_t                        _retryAt{ 0 };
	};
}

namespace Autosaver
{
	void Start(const std::filesystem::path& a_directory)
	{
		const auto settings = Settings::Load(a_directory / "FkingAutosave.ini");
		if (!Game::Init()) {
			REX::ERROR("Autosaving is disabled: this game version is not supported");
			return;
		}

		auto folder = settings.saveFolder.empty() ? Game::FindSaveFolder() : std::optional(settings.saveFolder);
		std::error_code error;
		if (folder && !std::filesystem::is_directory(*folder, error)) {
			REX::WARN("Save folder {} not found: saving, but not deleting old autosaves", ToText(*folder));
			folder.reset();
		}

		const auto tasks = SFSE::GetTaskInterface();
		if (!tasks) {
			REX::ERROR("Autosaving is disabled: SFSE has no task interface, update SFSE");
			return;
		}

		auto saver = std::make_shared<Saver>(settings, folder);
		tasks->AddPermanentTask([saver] { saver->Tick(); });

		REX::INFO("Ready: autosave every {} min, keep {}, milestone every {} min, folder {}",
			settings.intervalMinutes, settings.keepAutosaves, settings.milestoneMinutes,
			folder ? ToText(*folder) : "unknown");
	}
}
