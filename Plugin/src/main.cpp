/*
 * Dont Touch My Favs
 * Lock inventory items in Starfield so they cannot be dropped, stored or sold.
 * https://github.com/Aeyos/Starfield-Dont-Touch-My-Favs
 */

#include "Hooks.h"

#include <Windows.h>

namespace
{
	[[nodiscard]] std::filesystem::path GetPluginDirectory()
	{
		HMODULE module = nullptr;
		::GetModuleHandleExW(
			GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<LPCWSTR>(&GetPluginDirectory),
			&module);

		wchar_t path[1024]{};
		::GetModuleFileNameW(module, path, static_cast<DWORD>(std::size(path)));
		return std::filesystem::path(path).parent_path();
	}
}

SFSE_PLUGIN_LOAD(const SFSE::LoadInterface* a_sfse)
{
	SFSE::Init(a_sfse);
	Hooks::Install(GetPluginDirectory());
	// Stay loaded even if this fails: some of the hooks may already point into this module.
	return true;
}
