#pragma once

#include "Settings.h"

namespace Autosaver
{
	// a_directory is where the plugin and its .ini live. Call from SFSE kPostDataLoad.
	void Start(const std::filesystem::path& a_directory);
}
