#pragma once

#include <cstdint>
#include <filesystem>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

// How many of each item have to stay with the player. Persisted as one item per line,
// "Plugin.esm|LocalFormID" for a full lock or "Plugin.esm|LocalFormID|min=20" for a
// minimum, so that it survives load-order changes. Deliberately free of game types.
class LockStore
{
public:
	using ToKey = std::string (*)(std::uint32_t a_formID);
	using ToForm = std::optional<std::uint32_t> (*)(std::string_view a_key);

	static constexpr std::uint32_t kNone = 0;
	static constexpr std::uint32_t kAll = std::numeric_limits<std::uint32_t>::max();

	void Load(std::filesystem::path a_path, ToKey a_toKey, ToForm a_toForm);

	// a_keep is kNone, kAll or the minimum to keep.
	void Set(std::uint32_t a_formID, std::uint32_t a_keep, bool a_isResource);

	[[nodiscard]] std::uint32_t GetKeep(std::uint32_t a_formID) const;
	[[nodiscard]] bool          HasResource() const;
	[[nodiscard]] std::size_t   Size() const;

	// False if the last write to disk failed.
	[[nodiscard]] bool Saved() const;

private:
	struct Entry
	{
		std::uint32_t keep{ kAll };
		bool          isResource{ false };
	};

	bool Save() const;

	mutable std::mutex                               _mutex;
	std::filesystem::path                            _path;
	ToKey                                            _toKey{ nullptr };
	std::map<std::string, Entry>                     _entries;
	std::unordered_map<std::uint32_t, std::uint32_t> _forms;  // keep, for entries whose plugin is loaded
	bool                                             _saved{ true };
};
