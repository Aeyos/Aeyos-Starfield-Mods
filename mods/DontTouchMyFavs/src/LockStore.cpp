#include "LockStore.h"

#include <algorithm>
#include <charconv>
#include <fstream>

namespace
{
	constexpr std::string_view kResourceSuffix = "|resource";
	constexpr std::string_view kMinimumTag = "|min=";
}

void LockStore::Load(std::filesystem::path a_path, ToKey a_toKey, ToForm a_toForm)
{
	const std::scoped_lock lock(_mutex);
	_path = std::move(a_path);
	_toKey = a_toKey;
	_entries.clear();
	_forms.clear();

	std::ifstream in(_path);
	for (std::string line; std::getline(in, line);) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		if (line.empty() || line.front() == '#') {
			continue;
		}

		Entry entry;
		if (line.ends_with(kResourceSuffix)) {
			entry.isResource = true;
			line.resize(line.size() - kResourceSuffix.size());
		}
		if (const auto tag = line.rfind(kMinimumTag); tag != std::string::npos) {
			const auto    first = line.data() + tag + kMinimumTag.size();
			const auto    last = line.data() + line.size();
			std::uint32_t minimum = 0;
			const auto [end, error] = std::from_chars(first, last, minimum);
			// An unreadable minimum stays a full lock, which cannot lose anything.
			if (error == std::errc{} && end == last && minimum != kNone) {
				entry.keep = minimum;
			}
			line.resize(tag);
		}

		// Entries from plugins that are not loaded right now are kept in the file.
		if (const auto form = a_toForm(line)) {
			_forms.insert_or_assign(*form, entry.keep);
		}
		_entries.insert_or_assign(std::move(line), entry);
	}
}

void LockStore::Set(std::uint32_t a_formID, std::uint32_t a_keep, bool a_isResource)
{
	const std::scoped_lock lock(_mutex);
	const auto             key = _toKey(a_formID);
	if (a_keep == kNone) {
		_forms.erase(a_formID);
		_entries.erase(key);
	} else {
		_forms.insert_or_assign(a_formID, a_keep);
		_entries.insert_or_assign(key, Entry{ a_keep, a_isResource });
	}
	_saved = Save();
}

std::uint32_t LockStore::GetKeep(std::uint32_t a_formID) const
{
	const std::scoped_lock lock(_mutex);
	const auto             it = _forms.find(a_formID);
	return it != _forms.end() ? it->second : kNone;
}

bool LockStore::HasResource() const
{
	const std::scoped_lock lock(_mutex);
	return std::ranges::any_of(_entries, [](const auto& a_entry) { return a_entry.second.isResource; });
}

std::size_t LockStore::Size() const
{
	const std::scoped_lock lock(_mutex);
	return _forms.size();
}

bool LockStore::Saved() const
{
	const std::scoped_lock lock(_mutex);
	return _saved;
}

bool LockStore::Save() const
{
	// Write to a side file first so a crash cannot leave a half-written list.
	auto temp = _path;
	temp += ".tmp";
	{
		std::ofstream out(temp, std::ios::trunc);
		out << "# Items locked by Dont Touch My Favs\n";
		for (const auto& [key, entry] : _entries) {
			out << key;
			if (entry.keep != kAll) {
				out << kMinimumTag << entry.keep;
			}
			out << (entry.isResource ? kResourceSuffix : "") << '\n';
		}
		out.close();
		if (!out) {
			return false;
		}
	}
	std::error_code ec;
	std::filesystem::rename(temp, _path, ec);
	return !ec;
}
