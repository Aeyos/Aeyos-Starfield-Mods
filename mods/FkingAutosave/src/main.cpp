/*
 * F-king AUTOSAVE!
 * Saves Starfield every few minutes and keeps an hourly save forever.
 */

#include "Autosaver.h"
#include "PluginDirectory.h"

SFSE_PLUGIN_LOAD(const SFSE::LoadInterface* a_sfse)
{
	SFSE::Init(a_sfse);

	// The console commands are only set up once the game has started.
	const auto messaging = SFSE::GetMessagingInterface();
	if (!messaging || !messaging->RegisterListener([](SFSE::MessagingInterface::Message* a_message) {
			if (a_message->type == SFSE::MessagingInterface::kPostDataLoad) {
				Autosaver::Start(GetPluginDirectory());
			}
		})) {
		REX::ERROR("Autosaving is disabled: could not listen to SFSE messages");
	}
	return true;
}
