#include "Game.h"

#include <charconv>
#include <cstring>
#include <format>

#include <Windows.h>

namespace
{
	// What the engine writes back for an item handle. RE::BGSInventoryInterface::GetInventoryObject
	// only reserves room for the first pointer, so the second one lands on its stack.
	struct ObjectInstance
	{
		RE::TESBoundObject* object{ nullptr };
		void*               instance{ nullptr };  // counted reference

		~ObjectInstance()
		{
			if (instance) {
				const auto refs = reinterpret_cast<volatile long*>(static_cast<std::byte*>(instance) + 0x8);
				if (_InterlockedDecrement(refs) == 0) {
					using Destroy = void (*)(void*, std::uint32_t);
					(*static_cast<Destroy**>(instance))[0](instance, 1);
				}
			}
		}
	};

	[[nodiscard]] std::optional<std::uint32_t> GetOwnerHandle(const RE::BGSInventoryInterface* a_interface, std::uint32_t a_itemHandle)
	{
		static const REL::Relocation<CRITICAL_SECTION*> agentLock{ REL::ID(888731) };

		const auto section = reinterpret_cast<CRITICAL_SECTION*>(agentLock.address());
		std::optional<std::uint32_t> owner;

		::EnterCriticalSection(section);
		const auto begin = a_interface->agentArray.data();
		const auto end = begin + a_interface->agentArray.size();
		const auto it = std::lower_bound(begin, end, a_itemHandle,
			[](const auto& a_agent, std::uint32_t a_handle) { return a_agent.handleID < a_handle; });
		if (it != end && it->handleID == a_itemHandle) {
			owner = it->itemOwner;
		}
		::LeaveCriticalSection(section);

		return owner;
	}

	[[nodiscard]] std::string_view GetFileName(const RE::BSTArray<RE::TESFile*>& a_files, std::uint32_t a_index)
	{
		if (a_index >= a_files.size() || !a_files[a_index]) {
			return {};
		}
		const auto             chars = a_files[a_index]->fileName;
		const std::string_view name{ chars, ::strnlen(chars, 260) };

		// Anything else means the structure is not what we think it is.
		const bool isPlugin = name.size() > 4 && name.size() < 260 && ::_strnicmp(name.data() + name.size() - 4, ".es", 3) == 0;
		return isPlugin ? name : std::string_view{};
	}

	[[nodiscard]] bool EqualsNoCase(std::string_view a_lhs, std::string_view a_rhs)
	{
		return a_lhs.size() == a_rhs.size() && ::_strnicmp(a_lhs.data(), a_rhs.data(), a_lhs.size()) == 0;
	}
}

namespace Game
{
	std::optional<Item> ResolveItem(std::uint32_t a_itemHandle)
	{
		const auto inventory = RE::BGSInventoryInterface::GetSingleton();
		if (!inventory || a_itemHandle == static_cast<std::uint32_t>(-1)) {
			return std::nullopt;
		}

		const auto owner = GetOwnerHandle(inventory, a_itemHandle);
		if (!owner) {
			return std::nullopt;
		}

		ObjectInstance  result;
		ObjectInstance* resultPtr = &result;
		using func_t = bool (*)(const RE::BGSInventoryInterface*, const std::uint32_t*, ObjectInstance***);
		static const REL::Relocation<func_t> getObject{ RE::ID::BGSInventoryInterface::GetInventoryObjectSub };

		auto closure = &resultPtr;
		if (!getObject(inventory, &a_itemHandle, &closure) || !result.object) {
			return std::nullopt;
		}

		return Item{ result.object->GetFormID(), IsPlayer(*owner), result.object->GetFormType() == RE::FormType::kIRES };
	}

	std::uint32_t CountCarried(std::uint32_t a_formID)
	{
		const auto    player = RE::PlayerCharacter::GetSingleton();
		std::uint32_t count = 0;
		if (player) {
			player->ForEachInventoryItem([&](const RE::BGSInventoryItem& a_item) {
				if (a_item.object->GetFormID() == a_formID) {
					for (const auto& stack : a_item.stacks) {
						count += stack.count;
					}
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
		}
		return count;
	}

	bool IsPlayer(std::uint32_t a_refHandle)
	{
		if (a_refHandle == 0) {
			return false;
		}

		using Handle = RE::BSPointerHandle<RE::TESObjectREFR>;
		static_assert(sizeof(Handle) == sizeof(a_refHandle));
		const auto ref = reinterpret_cast<const Handle&>(a_refHandle).get();
		return ref && ref->IsPlayerRef();
	}

	std::string FormToKey(std::uint32_t a_formID)
	{
		std::string_view file;
		std::uint32_t    local = a_formID;

		if (const auto data = RE::TESDataHandler::GetSingleton()) {
			const auto& files = data->compiledFileCollection;
			switch (const auto top = a_formID >> 24) {
			case 0xFF:  // created at runtime, belongs to no plugin
				break;
			case 0xFE:
				file = GetFileName(files.smallFiles, (a_formID >> 12) & 0xFFF);
				local = a_formID & 0xFFF;
				break;
			case 0xFD:
				file = GetFileName(files.mediumFiles, (a_formID >> 16) & 0xFF);
				local = a_formID & 0xFFFF;
				break;
			default:
				file = GetFileName(files.files, top);
				local = a_formID & 0xFFFFFF;
				break;
			}
		}

		return file.empty() ? std::format("|{:08X}", a_formID) : std::format("{}|{:06X}", file, local);
	}

	std::optional<std::uint32_t> KeyToForm(std::string_view a_key)
	{
		const auto split = a_key.find('|');
		if (split == std::string_view::npos) {
			return std::nullopt;
		}

		const auto    file = a_key.substr(0, split);
		const auto    digits = a_key.substr(split + 1);
		std::uint32_t local = 0;
		const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), local, 16);
		if (error != std::errc{} || end != digits.data() + digits.size()) {
			return std::nullopt;
		}
		if (file.empty()) {
			return local;
		}

		const auto data = RE::TESDataHandler::GetSingleton();
		if (!data) {
			return std::nullopt;
		}

		const auto indexOf = [&](const RE::BSTArray<RE::TESFile*>& a_files) -> std::optional<std::uint32_t> {
			for (std::uint32_t i = 0; i < a_files.size(); ++i) {
				if (EqualsNoCase(GetFileName(a_files, i), file)) {
					return i;
				}
			}
			return std::nullopt;
		};

		const auto& files = data->compiledFileCollection;
		if (const auto i = indexOf(files.files)) {
			return (*i << 24) | (local & 0xFFFFFF);
		}
		if (const auto i = indexOf(files.mediumFiles)) {
			return 0xFD000000 | (*i << 16) | (local & 0xFFFF);
		}
		if (const auto i = indexOf(files.smallFiles)) {
			return 0xFE000000 | (*i << 12) | (local & 0xFFF);
		}
		return std::nullopt;
	}
}
