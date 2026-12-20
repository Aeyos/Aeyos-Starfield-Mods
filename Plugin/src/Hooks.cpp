#include "Hooks.h"

#include "LockManager.h"

#include "DKUtil/Logger.hpp"

#include <algorithm>
#include <cstdint>
#include <chrono>
#include <string>
#include <filesystem>

#include <Windows.h>

namespace DontTouchMyFavs::Hooks
{
	namespace
	{
		constexpr std::size_t kInventoryTransferVFuncSlot = 0x09A;
		constexpr std::int32_t kLockKey = 0x46;
		constexpr std::uint32_t kPlayerContainerFormId = 0x00000014;
		constexpr std::chrono::milliseconds kHoldDuration{ 500 };

		UiProfile g_uiProfile = UiProfile::kVanilla;

		bool g_fWasDown = false;
		std::chrono::steady_clock::time_point g_fPressedAt{};

		[[nodiscard]] std::optional<std::uint32_t> GetUIntMember(
			const RE::Scaleform::GFx::Value& a_object,
			const char* a_name) noexcept
		{
			RE::Scaleform::GFx::Value value;
			if (!a_object.GetMember(a_name, &value)) {
				return std::nullopt;
			}
			if (value.IsUInt()) {
				return value.GetUInt();
			}
			if (value.IsInt()) {
				const auto number = value.GetInt();
				return number >= 0 ? std::optional<std::uint32_t>(static_cast<std::uint32_t>(number)) : std::nullopt;
			}
			return std::nullopt;
		}

		[[nodiscard]] RE::IMenu* GetInventoryMenu() noexcept
		{
			auto* ui = RE::UI::GetSingleton();
			if (!ui || !ui->IsMenuOpen(RE::BSFixedString("InventoryMenu"))) {
				return nullptr;
			}

			for (auto& menuPtr : ui->menuStack) {
				auto* menu = menuPtr.get();
				if (menu && menu->menuName == "InventoryMenu") {
					return menu;
				}
			}
			return nullptr;
		}

		void SetSelectedRowMarker(
			RE::Scaleform::GFx::Value& a_itemList,
			const RE::Scaleform::GFx::Value& a_selectedEntry,
			bool a_locked) noexcept
		{
			RE::Scaleform::GFx::Value selectedIndexValue;
			if (!a_itemList.GetMember("selectedClipIndex", &selectedIndexValue) ||
				(!selectedIndexValue.IsInt() && !selectedIndexValue.IsUInt())) {
				return;
			}

			const std::int32_t selectedIndex =
				selectedIndexValue.IsInt()
					? selectedIndexValue.GetInt()
					: static_cast<std::int32_t>(selectedIndexValue.GetUInt());
			if (selectedIndex < 0) {
				return;
			}

			RE::Scaleform::GFx::Value row;
			const RE::Scaleform::GFx::Value index(static_cast<std::int32_t>(selectedIndex));
			if (!a_itemList.Invoke("GetClipByIndex", &row, &index, 1) || !row.IsDisplayObject()) {
				return;
			}

			RE::Scaleform::GFx::Value countClip;
			if (!row.GetMember("Count_mc", &countClip) || !countClip.IsDisplayObject()) {
				return;
			}

			RE::Scaleform::GFx::Value textField;
			if (!countClip.GetMember("Text_tf", &textField)) {
				RE::Scaleform::GFx::Value textClip;
				if (countClip.GetMember("Text_mc", &textClip) && textClip.IsObject()) {
					textClip.GetMember("Text_tf", &textField);
				}
			}
			if (!textField.IsObject() && !textField.IsDisplayObject()) {
				return;
			}

			if (!a_locked) {
				const auto count = GetUIntMember(a_selectedEntry, "uCount").value_or(1);
				countClip.SetMember("visible", RE::Scaleform::GFx::Value(count > 1));
				textField.SetMember(
					"text",
					RE::Scaleform::GFx::Value(std::to_string(count).c_str()));
				return;
			}

			const auto count = GetUIntMember(a_selectedEntry, "uCount").value_or(1);
			countClip.SetMember("visible", RE::Scaleform::GFx::Value(true));
			textField.SetMember(
				"text",
				RE::Scaleform::GFx::Value(("[LOCK] " + std::to_string(count)).c_str()));
		}

		[[nodiscard]] bool GetSelectedInventoryItem(
			RE::IMenu*& a_menu,
			RE::Scaleform::GFx::Value& a_itemList,
			RE::Scaleform::GFx::Value& a_selectedEntry,
			std::uint32_t& a_itemFormId,
			std::uint32_t& a_quantity) noexcept
		{
			a_menu = GetInventoryMenu();
			if (!a_menu) {
				return false;
			}

			if (!a_menu->menuObj.GetMember("ItemList_mc", &a_itemList) || !a_itemList.IsObject()) {
				return false;
			}
			if (!a_itemList.GetMember("selectedEntry", &a_selectedEntry) || !a_selectedEntry.IsObject()) {
				return false;
			}

			auto formId = GetUIntMember(a_selectedEntry, "uFormID");
			if (!formId) {
				formId = GetUIntMember(a_selectedEntry, "uHandleID");
			}
			if (!formId) {
				return false;
			}

			a_itemFormId = *formId;
			a_quantity = GetUIntMember(a_selectedEntry, "uCount").value_or(1);
			return true;
		}

		void UpdateSelectedRow() noexcept
		{
			RE::IMenu* menu = nullptr;
			RE::Scaleform::GFx::Value itemList;
			RE::Scaleform::GFx::Value selectedEntry;
			std::uint32_t itemFormId = 0;
			std::uint32_t quantity = 1;
			if (!GetSelectedInventoryItem(menu, itemList, selectedEntry, itemFormId, quantity)) {
				return;
			}

			const bool locked = LockManager::GetSingleton().IsLocked(
				kPlayerContainerFormId,
				itemFormId);
			SetSelectedRowMarker(itemList, selectedEntry, locked);
		}

		void ProcessLockKey() noexcept
		{
			std::uint32_t foregroundProcessId = 0;
			GetWindowThreadProcessId(GetForegroundWindow(), reinterpret_cast<DWORD*>(&foregroundProcessId));
			if (foregroundProcessId != GetCurrentProcessId()) {
				g_fWasDown = false;
				g_fPressedAt = {};
				return;
			}

			const bool down = (GetAsyncKeyState(kLockKey) & 0x8000) != 0;
			RE::IMenu* menu = nullptr;
			RE::Scaleform::GFx::Value itemList;
			RE::Scaleform::GFx::Value selectedEntry;
			std::uint32_t itemFormId = 0;
			std::uint32_t quantity = 1;
			const bool hasSelectedItem =
				GetSelectedInventoryItem(menu, itemList, selectedEntry, itemFormId, quantity);

			if (down && !g_fWasDown && hasSelectedItem) {
				g_fPressedAt = std::chrono::steady_clock::now();
			} else if (!down && g_fWasDown) {
				if (hasSelectedItem) {
					const auto heldFor =
						std::chrono::duration_cast<std::chrono::milliseconds>(
							std::chrono::steady_clock::now() - g_fPressedAt);
					auto& locks = LockManager::GetSingleton();

					if (heldFor >= kHoldDuration) {
						if (!locks.IsLocked(kPlayerContainerFormId, itemFormId)) {
							locks.Lock(kPlayerContainerFormId, itemFormId);
						}
						locks.SetMinimum(kPlayerContainerFormId, itemFormId, static_cast<std::int32_t>(quantity));
						INFO(
							"Set minimum quantity {} for item {:08X}",
							quantity,
							itemFormId);
					} else if (locks.IsLocked(kPlayerContainerFormId, itemFormId)) {
						locks.Unlock(kPlayerContainerFormId, itemFormId);
						INFO("Unlocked item {:08X}", itemFormId);
					} else {
						locks.Lock(kPlayerContainerFormId, itemFormId);
						INFO("Locked item {:08X}", itemFormId);
					}

					locks.Save();
					SetSelectedRowMarker(
						itemList,
						selectedEntry,
						locks.IsLocked(kPlayerContainerFormId, itemFormId));
				}
				g_fPressedAt = {};
			}

			g_fWasDown = down && hasSelectedItem;
		}

		void ProcessInventoryUi() noexcept
		{
			ProcessLockKey();
			UpdateSelectedRow();
		}

		class TransferHook
		{
		public:
			static bool Install()
			{
				REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE::TESObjectREFR[0] };
				if (vtable.address() == 0) {
					return false;
				}

				original = vtable.write_vfunc(kInventoryTransferVFuncSlot, Thunk);
				return original.address() != 0;
			}

		private:
			static void Thunk(
				RE::TESObjectREFR* a_destination,
				RE::TESBoundObject* a_object,
				RE::BSTSmartPointer<RE::ExtraDataList> a_extra,
				std::int32_t a_count,
				RE::TESObjectREFR* a_oldContainer,
				RE::ITEM_TRANSFER_REASON a_reason)
			{
				if (!a_destination || !a_object || a_count <= 0) {
					return;
				}

				if (a_oldContainer) {
					const auto sourceFormId = a_oldContainer->GetFormID();
					const auto itemFormId = a_object->GetFormID();
					std::int32_t sourceQuantity = 0;

					a_oldContainer->ForEachInventoryItem(
						[&](const RE::BGSInventoryItem& a_item) -> RE::BSContainer::ForEachResult {
							if (a_item.object == a_object) {
								for (const auto& stack : a_item.stacks) {
									sourceQuantity += stack.count;
								}
							}
							return RE::BSContainer::ForEachResult::kContinue;
						});

					if (!LockManager::GetSingleton().CanTransfer(
							sourceFormId,
							itemFormId,
							sourceQuantity,
							a_count)) {
						WARN(
							"Blocked transfer of item {:08X} from container {:08X}: count={}, reason={}",
							itemFormId,
							sourceFormId,
							a_count,
							static_cast<std::uint32_t>(a_reason));
						return;
					}
				}

				original(a_destination, a_object, a_extra, a_count, a_oldContainer, a_reason);
			}

			using AddObjectToContainer = void (*)(RE::TESObjectREFR*, RE::TESBoundObject*, RE::BSTSmartPointer<RE::ExtraDataList>, std::int32_t, RE::TESObjectREFR*, RE::ITEM_TRANSFER_REASON);
			static inline REL::Relocation<AddObjectToContainer> original;
		};
	}

	UiProfile DetectUiProfile() noexcept
	{
		std::error_code ec;
		const bool praxis =
			std::filesystem::exists("Data/Interface/PraxisUI.ini", ec) &&
			!ec &&
			std::filesystem::exists("Data/Interface/inventorymenu.swf", ec) &&
			!ec &&
			std::filesystem::exists("Data/Interface/containermenu.swf", ec) &&
			!ec;
		if (praxis) {
			return UiProfile::kPraxis;
		}

		if (std::filesystem::exists("Data/Interface/StarUI Inventory (default).ini", ec) && !ec) {
			return UiProfile::kStarUi;
		}

		return UiProfile::kVanilla;
	}

	const char* GetUiProfileName(UiProfile a_profile) noexcept
	{
		switch (a_profile) {
		case UiProfile::kPraxis:
			return "PraxisUI";
		case UiProfile::kStarUi:
			return "StarUI";
		case UiProfile::kVanilla:
		default:
			return "Vanilla";
		}
	}

	bool Install() noexcept
	{
		g_uiProfile = DetectUiProfile();
		INFO("Detected UI profile: {}", GetUiProfileName(g_uiProfile));
		const auto runtime = REL::Module::get().version();
		if (runtime != REL::Version(1, 8, 86, 0) &&
			runtime != REL::Version(1, 7, 36, 0)) {
			WARN(
				"Runtime {} has no verified address-library layout; runtime hooks remain disabled",
				runtime.string());
			return false;
		}
		const bool transfer = TransferHook::Install();
		INFO("Dont Touch My Favs hook: transfer={}", transfer);

		if (const auto* tasks = SFSE::GetTaskInterface()) {
			tasks->AddPermanentTask([]() noexcept {
				ProcessInventoryUi();
			});
		}
		return transfer;
	}

	void UpdateInventoryUi() noexcept
	{
		ProcessInventoryUi();
	}
}
