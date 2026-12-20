#include "Hooks.h"

#include "LockManager.h"

#include "DKUtil/Logger.hpp"

#include <algorithm>
#include <cstdint>

namespace DontTouchMyFavs::Hooks
{
	namespace
	{
		constexpr std::size_t kInventoryTransferVFuncSlot = 0x09A;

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

	bool Install() noexcept
	{
		const bool transfer = TransferHook::Install();
		INFO("Dont Touch My Favs hook: transfer={}", transfer);
		return transfer;
	}
}
