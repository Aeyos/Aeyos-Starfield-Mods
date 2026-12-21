#pragma once

namespace Hooks
{
	// a_directory is where the plugin, its .ini and its lock list live.
	void Install(const std::filesystem::path& a_directory);
}
