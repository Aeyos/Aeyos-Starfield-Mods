#pragma once

#include <cstdint>

// Decides when a save is due, from the game's play time alone. Needs no game.
//
// Loading a save makes play time jump. A jump starts the count again, so that loading a
// game does not save right away and a milestone that was already passed is not repeated.
class Schedule
{
public:
	enum class Kind
	{
		kNone,
		kAutosave,
		kMilestone  // also counts as an autosave
	};

	// A change of play time larger than this between two calls is taken as a loaded game.
	static constexpr std::uint64_t kJumpMs = 30'000;

	// a_milestoneMs of 0 means no milestones.
	Schedule(std::uint64_t a_intervalMs, std::uint64_t a_milestoneMs) :
		_intervalMs(a_intervalMs),
		_milestoneMs(a_milestoneMs)
	{}

	// Call regularly with the current play time. A due save stays due until Saved is called.
	Kind Update(std::uint64_t a_playTimeMs)
	{
		if (!_started || a_playTimeMs < _lastMs || a_playTimeMs - _lastMs > kJumpMs) {
			_started = true;
			++_generation;
			_nextAutosaveMs = a_playTimeMs + _intervalMs;
			_milestonesDone = Milestones(a_playTimeMs);
		}
		_lastMs = a_playTimeMs;

		if (Milestones(a_playTimeMs) > _milestonesDone) {
			return Kind::kMilestone;
		}
		return a_playTimeMs >= _nextAutosaveMs ? Kind::kAutosave : Kind::kNone;
	}

	// The play time the milestone that is due is named after, such as exactly 2 hours.
	[[nodiscard]] std::uint64_t MilestoneMs(std::uint64_t a_playTimeMs) const
	{
		return Milestones(a_playTimeMs) * _milestoneMs;
	}

	// Changes each time play time jumps. Pass the value from when the save was requested to Saved.
	[[nodiscard]] std::uint32_t Generation() const { return _generation; }

	// A save requested at a_playTimeMs was written. Ignored if a game was loaded since.
	void Saved(Kind a_kind, std::uint64_t a_playTimeMs, std::uint32_t a_generation)
	{
		if (a_generation != _generation || a_kind == Kind::kNone) {
			return;
		}
		_nextAutosaveMs = a_playTimeMs + _intervalMs;
		if (a_kind == Kind::kMilestone) {
			_milestonesDone = Milestones(a_playTimeMs);
		}
	}

private:
	[[nodiscard]] std::uint64_t Milestones(std::uint64_t a_playTimeMs) const
	{
		return _milestoneMs ? a_playTimeMs / _milestoneMs : 0;
	}

	std::uint64_t _intervalMs;
	std::uint64_t _milestoneMs;
	std::uint64_t _lastMs{ 0 };
	std::uint64_t _nextAutosaveMs{ 0 };
	std::uint64_t _milestonesDone{ 0 };
	std::uint32_t _generation{ 0 };
	bool          _started{ false };
};
