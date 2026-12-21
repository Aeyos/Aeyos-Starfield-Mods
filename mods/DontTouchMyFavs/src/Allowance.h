#pragma once

#include "LockStore.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <unordered_map>

// Decides how many of an item may leave the player. "Store all" can move several stacks
// of one item before the inventory count changes, so what was just granted is remembered
// until the count moves or a moment has passed.
class Allowance
{
public:
	using Clock = std::chrono::steady_clock;

	[[nodiscard]] static std::uint32_t Excess(std::uint32_t a_keep, std::uint32_t a_owned)
	{
		return a_keep == LockStore::kAll || a_owned <= a_keep ? 0 : a_owned - a_keep;
	}

	// Returns how many of a_requested may go.
	std::uint32_t Take(std::uint32_t a_formID, std::uint32_t a_keep, std::uint32_t a_owned, std::uint32_t a_requested, Clock::time_point a_now)
	{
		if (a_keep == LockStore::kNone) {
			return a_requested;
		}

		auto& recent = _recent[a_formID];
		if (recent.owned != a_owned || a_now - recent.time > std::chrono::milliseconds(250)) {
			recent = { a_owned, 0, a_now };
		}
		const auto excess = Excess(a_keep, a_owned);
		const auto granted = (std::min)(a_requested, excess - (std::min)(excess, recent.granted));
		recent.granted += granted;
		recent.time = a_now;
		return granted;
	}

private:
	struct Recent
	{
		std::uint32_t     owned{ 0 };
		std::uint32_t     granted{ 0 };
		Clock::time_point time{};
	};

	std::unordered_map<std::uint32_t, Recent> _recent;
};
