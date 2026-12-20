/*
 * Dont Touch My Favs
 * Starfield lock and minimum-quantity inventory mod
 * https://github.com/Aeyos/Starfield-Dont-Touch-My-Favs
 */

#include "DKUtil/Hook.hpp"

namespace
{
	void MessageCallback(SFSE::MessagingInterface::Message* a_msg) noexcept
	{
		switch (a_msg->type) {
		case SFSE::MessagingInterface::kPostLoad:
			INFO("Post-load phase reached");
			break;
		case SFSE::MessagingInterface::kGameLoaded:
			INFO("Save game loaded");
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
	DKUtil::Logger::Init(Plugin::NAME, std::to_string(Plugin::Version));
	INFO("{} v{} loaded", Plugin::NAME, Plugin::Version);
	INFO("Container lock and minimum-quantity UI hooks are pending implementation");

	SFSE::GetMessagingInterface()->RegisterListener(MessageCallback);
	return true;
}
