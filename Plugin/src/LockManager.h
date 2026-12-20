#pragma once

#include <cstdint>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <utility>

namespace DontTouchMyFavs
{
	struct LockKey
	{
		std::uint32_t containerFormId;
		std::uint32_t itemFormId;

		bool operator==(const LockKey&) const noexcept = default;
	};

	struct LockKeyHash
	{
		std::size_t operator()(const LockKey& a_key) const noexcept
		{
			const std::uint64_t combined =
				(static_cast<std::uint64_t>(a_key.containerFormId) << 32) |
				a_key.itemFormId;
			return std::hash<std::uint64_t>{}(combined);
		}
	};

	struct LockState
	{
		std::int32_t minimumQuantity{ 0 };
	};

	class LockManager
	{
	public:
		static LockManager& GetSingleton() noexcept
		{
			static LockManager singleton;
			return singleton;
		}

		void Lock(std::uint32_t a_containerFormId, std::uint32_t a_itemFormId) noexcept;
		void Unlock(std::uint32_t a_containerFormId, std::uint32_t a_itemFormId) noexcept;
		void SetMinimum(std::uint32_t a_containerFormId, std::uint32_t a_itemFormId, std::int32_t a_quantity) noexcept;

		[[nodiscard]] bool IsLocked(std::uint32_t a_containerFormId, std::uint32_t a_itemFormId) noexcept;
		[[nodiscard]] std::optional<LockState> Get(std::uint32_t a_containerFormId, std::uint32_t a_itemFormId) noexcept;

		[[nodiscard]] bool CanTransfer(
			std::uint32_t a_containerFormId,
			std::uint32_t a_itemFormId,
			std::int32_t a_sourceQuantity,
			std::int32_t a_requestedQuantity) noexcept;

		void Clear() noexcept;
		bool Load();
		bool Save() noexcept;

	private:
		std::mutex _mutex;
		std::unordered_map<LockKey, LockState, LockKeyHash> _locks;
	};
}
