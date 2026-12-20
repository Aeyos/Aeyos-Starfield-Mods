#pragma once

namespace DontTouchMyFavs::Hooks
{
	enum class UiProfile
	{
		kVanilla,
		kPraxis,
		kStarUi,
	};

	[[nodiscard]] bool Install() noexcept;
	void UpdateInventoryUi() noexcept;
	[[nodiscard]] UiProfile DetectUiProfile() noexcept;
	[[nodiscard]] const char* GetUiProfileName(UiProfile a_profile) noexcept;
}
