#pragma once

// Thin wrappers over the engine structures this plugin relies on.
// Everything here was checked against the Starfield 1.16.244 executable.
namespace Game
{
	struct Item
	{
		std::uint32_t formID;
		bool          ownedByPlayer;
		bool          isResource;
	};

	// Resolves the item handle used by the inventory menus (uHandleID / uItemHandle).
	[[nodiscard]] std::optional<Item> ResolveItem(std::uint32_t a_itemHandle);

	// How many of an item the player carries, across all stacks.
	[[nodiscard]] std::uint32_t CountCarried(std::uint32_t a_formID);

	// a_refHandle is a reference handle, such as uFromContainerHandle.
	[[nodiscard]] bool IsPlayer(std::uint32_t a_refHandle);

	// "Plugin.esm|LocalFormID" and back.
	[[nodiscard]] std::string                  FormToKey(std::uint32_t a_formID);
	[[nodiscard]] std::optional<std::uint32_t> KeyToForm(std::string_view a_key);
}
