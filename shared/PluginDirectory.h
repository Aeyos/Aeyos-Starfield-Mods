#pragma once

#include <filesystem>
#include <iterator>

#include <Windows.h>

// The folder of the DLL this is compiled into, where its .ini lives.
[[nodiscard]] inline std::filesystem::path GetPluginDirectory()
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
