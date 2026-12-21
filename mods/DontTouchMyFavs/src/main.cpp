/*
 * Dont Touch My Favs
 * Lock inventory items in Starfield so they cannot be dropped, stored or sold.
 * https://github.com/Aeyos/Starfield-Dont-Touch-My-Favs
 */

#include "Hooks.h"
#include "PluginDirectory.h"

SFSE_PLUGIN_LOAD(const SFSE::LoadInterface* a_sfse)
{
	SFSE::Init(a_sfse);
	Hooks::Install(GetPluginDirectory());
	// Stay loaded even if this fails: some of the hooks may already point into this module.
	return true;
}
