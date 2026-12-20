/*
 * Dont Touch My Favs
 * Starfield lock and minimum-quantity inventory mod
 * https://github.com/Aeyos/Starfield-Dont-Touch-My-Favs
 */

#include "LockManager.h"
#include "Hooks.h"

namespace
{
	void MessageCallback(SFSE::MessagingInterface::Message* a_msg) noexcept
	{
		switch (a_msg->type) {
		case SFSE::MessagingInterface::kPostLoad:
			INFO("Post-load phase reached");
			break;
		case SFSE::MessagingInterface::kPostPostLoad:
			INFO(
				"Detected UI profile: {}",
				DontTouchMyFavs::Hooks::GetUiProfileName(
					DontTouchMyFavs::Hooks::DetectUiProfile()));
			INFO("Runtime hooks disabled by safe compatibility mode");
			break;
		default:
			break;
		}
	}
}

DLLEXPORT bool SFSEAPI SFSEPlugin_Load(const SFSE::LoadInterface* a_sfse)
{
#ifndef NDEBUG
	MessageBoxA(NULL, "Dont Touch My Favs loaded. Attach the debugger or continue execution.", Plugin::NAME.data(), NULL);
#endif

	SFSE::Init(a_sfse, false);
	INFO("{} v{} loaded", Plugin::NAME, Plugin::Version);
	INFO("Container lock and minimum-quantity subsystem initialized");

	DontTouchMyFavs::LockManager::GetSingleton().Load();

	SFSE::GetMessagingInterface()->RegisterListener(MessageCallback);
	return true;
}
