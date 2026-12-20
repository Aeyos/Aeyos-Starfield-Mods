#include "LockManager.h"

#include "DKUtil/Logger.hpp"

#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

namespace DontTouchMyFavs
{
	namespace
	{
		std::filesystem::path GetSavePath()
		{
			return std::filesystem::path("Data") /
				"SFSE" /
				"Plugins" /
				"DontTouchMyFavs" /
				"Locks.json";
		}
	}

	void LockManager::Lock(
		std::uint32_t a_containerFormId,
		std::uint32_t a_itemFormId) noexcept
	{
		const std::scoped_lock lock(_mutex);
		_locks.try_emplace(
			LockKey{ a_containerFormId, a_itemFormId },
			LockState{ .minimumQuantity = 0 });
	}

	void LockManager::Unlock(
		std::uint32_t a_containerFormId,
		std::uint32_t a_itemFormId) noexcept
	{
		const std::scoped_lock lock(_mutex);
		_locks.erase(LockKey{ a_containerFormId, a_itemFormId });
	}

	void LockManager::SetMinimum(
		std::uint32_t a_containerFormId,
		std::uint32_t a_itemFormId,
		std::int32_t a_quantity) noexcept
	{
		const std::scoped_lock lock(_mutex);
		const auto quantity = std::max<std::int32_t>(0, a_quantity);
		auto& state = _locks[LockKey{ a_containerFormId, a_itemFormId }];
		state.minimumQuantity = quantity;
	}

	bool LockManager::IsLocked(
		std::uint32_t a_containerFormId,
		std::uint32_t a_itemFormId) noexcept
	{
		const std::scoped_lock lock(_mutex);
		return _locks.contains(LockKey{ a_containerFormId, a_itemFormId });
	}

	std::optional<LockState> LockManager::Get(
		std::uint32_t a_containerFormId,
		std::uint32_t a_itemFormId) noexcept
	{
		const std::scoped_lock lock(_mutex);
		if (const auto it = _locks.find(LockKey{ a_containerFormId, a_itemFormId }); it != _locks.end()) {
			return it->second;
		}
		return std::nullopt;
	}

	bool LockManager::CanTransfer(
		std::uint32_t a_containerFormId,
		std::uint32_t a_itemFormId,
		std::int32_t a_sourceQuantity,
		std::int32_t a_requestedQuantity) noexcept
	{
		const std::scoped_lock lock(_mutex);
		const auto it = _locks.find(LockKey{ a_containerFormId, a_itemFormId });
		if (it == _locks.end()) {
			return true;
		}

		const auto minimum = it->second.minimumQuantity;
		if (minimum == 0) {
			return false;
		}

		if (a_sourceQuantity < 0 || a_requestedQuantity < 0) {
			return false;
		}

		return a_sourceQuantity - a_requestedQuantity >= minimum;
	}

	void LockManager::Clear() noexcept
	{
		const std::scoped_lock lock(_mutex);
		_locks.clear();
	}

	bool LockManager::Load()
	{
		const auto path = GetSavePath();
		std::error_code ec;
		if (!std::filesystem::exists(path, ec) || ec) {
			return true;
		}

		std::ifstream input(path);
		if (!input) {
			ERROR("Could not open lock file: {}", path.string());
			return false;
		}

		try {
			nlohmann::json document;
			input >> document;
			if (!document.is_object() || !document.contains("locks") || !document["locks"].is_array()) {
				ERROR("Lock file has an invalid schema: {}", path.string());
				return false;
			}

			const std::scoped_lock lock(_mutex);
			_locks.clear();
			for (const auto& entry : document["locks"]) {
				if (!entry.contains("containerFormId") ||
					!entry.contains("itemFormId") ||
					!entry.contains("minimumQuantity")) {
					continue;
				}

				LockKey key{
					entry["containerFormId"].get<std::uint32_t>(),
					entry["itemFormId"].get<std::uint32_t>(),
				};
				_locks.emplace(
					key,
					LockState{ .minimumQuantity =
						std::max<std::int32_t>(0, entry["minimumQuantity"].get<std::int32_t>()) });
			}
			INFO("Loaded {} container item locks", _locks.size());
			return true;
		} catch (const std::exception& exception) {
			ERROR("Could not parse lock file {}: {}", path.string(), exception.what());
			return false;
		}
	}

	bool LockManager::Save() noexcept
	{
		const auto path = GetSavePath();
		std::error_code ec;
		std::filesystem::create_directories(path.parent_path(), ec);
		if (ec) {
			return false;
		}

		nlohmann::json document;
		document["locks"] = nlohmann::json::array();

		{
			const std::scoped_lock lock(_mutex);
			for (const auto& [key, state] : _locks) {
				document["locks"].push_back({
					{ "containerFormId", key.containerFormId },
					{ "itemFormId", key.itemFormId },
					{ "minimumQuantity", state.minimumQuantity },
				});
			}
		}

		std::ofstream output(path, std::ios::trunc);
		if (!output) {
			return false;
		}
		output << document.dump(2);
		return static_cast<bool>(output);
	}
}
