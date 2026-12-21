#include "Hooks.h"

#include "Allowance.h"
#include "Game.h"
#include "LockStore.h"
#include "Settings.h"

#include <charconv>
#include <chrono>
#include <cstring>
#include <format>
#include <mutex>

#include <Windows.h>

namespace
{
	using Value = RE::Scaleform::GFx::Value;

	Settings              g_settings;
	std::filesystem::path g_lockFile;

	// Loaded on first use: form IDs can only be resolved once the game data is in memory.
	LockStore& Locks()
	{
		static LockStore      store;
		static std::once_flag loaded;
		std::call_once(loaded, [] {
			store.Load(g_lockFile, Game::FormToKey, Game::KeyToForm);
			REX::INFO("Loaded {} locked item(s)", store.Size());
		});
		return store;
	}

	// How many may still leave the player, or nothing if the item is not restricted.
	[[nodiscard]] std::optional<std::uint32_t> GetExcess(std::uint32_t a_itemHandle)
	{
		const auto item = Game::ResolveItem(a_itemHandle);
		const auto keep = item && item->ownedByPlayer ? Locks().GetKeep(item->formID) : LockStore::kNone;
		if (keep == LockStore::kNone) {
			return std::nullopt;
		}
		return keep == LockStore::kAll ? 0 : Allowance::Excess(keep, Game::CountCarried(item->formID));
	}

	// Returns how many of a_requested may leave their owner.
	[[nodiscard]] std::uint32_t TakeAllowance(std::uint32_t a_itemHandle, std::uint32_t a_requested)
	{
		static Allowance allowance;

		const auto item = Game::ResolveItem(a_itemHandle);
		const auto keep = item && item->ownedByPlayer ? Locks().GetKeep(item->formID) : LockStore::kNone;
		if (keep == LockStore::kNone) {
			return a_requested;
		}
		return allowance.Take(item->formID, keep, Game::CountCarried(item->formID), a_requested, Allowance::Clock::now());
	}

	void SetKeep(const Game::Item& a_item, std::uint32_t a_keep)
	{
		Locks().Set(a_item.formID, a_keep, a_item.isResource);

		const auto key = Game::FormToKey(a_item.formID);
		if (a_keep == LockStore::kNone) {
			REX::INFO("Unlocked {}", key);
		} else if (a_keep == LockStore::kAll) {
			REX::INFO("Locked {}", key);
		} else {
			REX::INFO("Keeping at least {} of {}", a_keep, key);
		}
		if (!Locks().Saved()) {
			REX::WARN("Could not write {}", g_lockFile.string());
		}
	}

	// --- Scaleform helpers -------------------------------------------------

	[[nodiscard]] Value GetMember(const Value& a_object, const char* a_name)
	{
		Value result;
		if (a_object.IsObject()) {
			a_object.GetMember(a_name, &result);
		}
		return result;
	}

	[[nodiscard]] bool GetBool(const Value& a_object, const char* a_name)
	{
		const auto value = GetMember(a_object, a_name);
		return value.IsBoolean() && value.GetBoolean();
	}

	[[nodiscard]] std::optional<std::int64_t> GetInteger(const Value& a_object, const char* a_name)
	{
		const auto value = GetMember(a_object, a_name);
		if (value.IsInt()) {
			return value.GetInt();
		}
		if (value.IsUInt()) {
			return value.GetUInt();
		}
		if (value.IsNumber()) {
			return static_cast<std::int64_t>(value.GetNumber());
		}
		return std::nullopt;
	}

	[[nodiscard]] Value CallWithIndex(Value& a_object, const char* a_method, std::int64_t a_index)
	{
		Value       result;
		const Value index(static_cast<std::int32_t>(a_index));
		a_object.Invoke(a_method, &result, &index, 1);
		return result;
	}

	[[nodiscard]] std::optional<std::uint32_t> GetItemHandle(const Value& a_entry)
	{
		const auto handle = GetInteger(a_entry, "uHandleID");
		return handle ? std::optional(static_cast<std::uint32_t>(*handle)) : std::nullopt;
	}

	// --- Per-frame menu work -----------------------------------------------

	enum class Menu
	{
		kInventory,
		kContainer,
		kBarter
	};

	enum class Press
	{
		kNone,
		kTap,
		kHold
	};

	// A tap is reported on release, a hold as soon as it is long enough. A key that is
	// already down when the menu opens does not count.
	[[nodiscard]] Press PollLockKey()
	{
		using Clock = std::chrono::steady_clock;
		static Clock::time_point lastPoll{};
		static Clock::time_point pressedAt{};
		static bool              wasDown = false;
		static bool              armed = false;

		const auto now = Clock::now();
		const bool resumed = now - lastPoll > 250ms;
		lastPoll = now;

		DWORD process = 0;
		::GetWindowThreadProcessId(::GetForegroundWindow(), &process);
		const bool usable = !resumed && process == ::GetCurrentProcessId();
		const bool down = (::GetAsyncKeyState(g_settings.lockKey) & 0x8000) != 0;

		auto result = Press::kNone;
		if (!usable) {
			armed = false;
		} else if (down && !wasDown) {
			armed = true;
			pressedAt = now;
		} else if (armed && !down) {
			armed = false;
			result = Press::kTap;
		} else if (armed && now - pressedAt >= 500ms) {
			armed = false;
			result = Press::kHold;
		}
		wasDown = down;
		return result;
	}

	[[nodiscard]] bool IsAnotherMenuOnTop()
	{
		const auto ui = RE::UI::GetSingleton();
		return !ui || ui->IsMenuOpen("Console") || ui->IsMenuOpen("MessageBoxMenu") || ui->IsMenuOpen("FavoritesMenu");
	}

	// Choosing a minimum borrows the menu's own quantity window. It is opened through the
	// drop or transfer button; when the player confirms, the resulting drop or transfer
	// event is taken as the answer and never reaches the game.
	class MinimumPicker
	{
	public:
		void Open(Value& a_menu, const char* a_window, const char* a_userEvent, std::uint32_t a_itemHandle, const Game::Item& a_item, std::uint32_t a_count)
		{
			// Before the call, so that nothing it triggers can move the item.
			_itemHandle = a_itemHandle;
			_item = a_item;
			_closedAt.reset();

			const Value args[]{ a_userEvent, false };
			a_menu.Invoke("ProcessUserEvent", nullptr, args, 2);

			const auto window = GetMember(a_menu, a_window);
			if (!GetBool(window, "visible")) {
				// The menu did not offer a choice, so keep what is there.
				if (_itemHandle) {
					_itemHandle.reset();
					SetKeep(a_item, a_count);
				}
				return;
			}

			const auto keep = Locks().GetKeep(a_item.formID);
			if (keep != LockStore::kNone && keep != LockStore::kAll) {
				auto slider = GetMember(window, "QuantityMeter_mc");
				if (slider.IsObject()) {
					slider.SetMember("value", Value(static_cast<double>(keep)));
				}
			}
		}

		// Called every frame with the menu's quantity window.
		void Update(const Value& a_window)
		{
			if (!_itemHandle) {
				return;
			}
			const auto now = Allowance::Clock::now();
			if (GetBool(a_window, "visible")) {
				if (_closedAt) {
					_itemHandle.reset();  // opened again, this time by the player
					return;
				}
				auto header = GetMember(a_window, "HeaderText_tf");
				if (header.IsObject()) {
					header.SetMember("text", Value("KEEP AT LEAST"));
				}
			} else if (!_closedAt) {
				_closedAt = now;  // the answer may still be on its way
			} else if (now - *_closedAt > 500ms) {
				_itemHandle.reset();
			}
		}

		// True if the event was the answer to our question.
		[[nodiscard]] bool Consume(std::uint32_t a_itemHandle, std::uint32_t a_count)
		{
			if (!_itemHandle || *_itemHandle != a_itemHandle) {
				return false;
			}
			_itemHandle.reset();
			SetKeep(_item, (std::max)(a_count, 1u));
			return true;
		}

		[[nodiscard]] bool IsActive() const { return _itemHandle.has_value(); }

	private:
		std::optional<std::uint32_t>                _itemHandle;
		Game::Item                                  _item{};
		std::optional<Allowance::Clock::time_point> _closedAt;
	};

	MinimumPicker g_picker;

	template <Menu M>
	void HandlePress(Press a_press, Value& a_menu, const Value& a_list)
	{
		if (!GetBool(a_list, "visible") || GetBool(a_list, "disableInput") || IsAnotherMenuOnTop()) {
			return;
		}

		const auto entry = GetMember(a_list, "selectedEntry");
		const auto handle = GetItemHandle(entry);
		const auto item = handle ? Game::ResolveItem(*handle) : std::nullopt;
		// At a vendor the other lists are goods for sale. In a container or ship they are
		// the player's own things, and the lock takes effect once they are picked up.
		if (!item || (!item->ownedByPlayer && M != Menu::kContainer)) {
			return;
		}

		if (a_press == Press::kTap) {
			const bool restricted = Locks().GetKeep(item->formID) != LockStore::kNone;
			SetKeep(*item, restricted ? LockStore::kNone : LockStore::kAll);
			return;
		}

		// Below this the menus act on a single item instead of asking how many.
		constexpr std::int64_t kQuantityWindowMinimum = 5;
		const auto             count = (std::max<std::int64_t>)(GetInteger(entry, "uCount").value_or(1), 1);
		if (M == Menu::kBarter || count < kQuantityWindowMinimum) {
			SetKeep(*item, static_cast<std::uint32_t>(count));
		} else if constexpr (M == Menu::kInventory) {
			g_picker.Open(a_menu, "QuantityMenu_mc", "XButton", *handle, *item, static_cast<std::uint32_t>(count));
		} else {
			g_picker.Open(a_menu, "ConfirmWindow_mc", "Accept", *handle, *item, static_cast<std::uint32_t>(count));
		}
	}

	// Length of a "[20] " prefix written by MarkRows, or 0.
	[[nodiscard]] std::size_t GetMinimumMarkerLength(std::string_view a_text)
	{
		if (!a_text.starts_with('[')) {
			return 0;
		}
		const auto end = a_text.find_first_not_of("0123456789", 1);
		return end != std::string_view::npos && end > 1 && a_text.substr(end).starts_with("] ") ? end + 2 : 0;
	}

	// Rows are recycled while scrolling and rewritten by the menu, so the marker is
	// reconciled with the lock state instead of being set once.
	template <Menu M>
	void MarkRows(Value& a_list)
	{
		static bool anyMarked = false;
		const auto& marker = g_settings.marker;
		if (marker.empty() || (!anyMarked && Locks().Size() == 0)) {
			return;
		}

		const auto rows = GetInteger(a_list, "totalEntryClips").value_or(0);
		for (std::int64_t i = 0; i < rows; ++i) {
			const auto row = CallWithIndex(a_list, "GetClipByIndex", i);
			const auto index = GetInteger(row, "itemIndex");
			if (!index || *index < 0 || !GetBool(row, "visible")) {
				continue;
			}

			// The inventory has Name_mc.Text_tf, the other two Name_mc.Text_mc.Text_tf.
			const auto name = GetMember(row, "Name_mc");
			auto       field = GetMember(name, "Text_tf");
			if (!field.IsObject()) {
				field = GetMember(GetMember(name, "Text_mc"), "Text_tf");
			}
			const auto text = GetMember(field, "text");
			if (!text.IsString() || !text.GetString()) {
				continue;
			}

			const auto  entry = CallWithIndex(a_list, "GetDataForEntry", *index);
			const auto  handle = GetItemHandle(entry);
			const auto  item = handle ? Game::ResolveItem(*handle) : std::nullopt;
			const bool  relevant = item && (item->ownedByPlayer || M == Menu::kContainer);
			const auto  keep = relevant ? Locks().GetKeep(item->formID) : LockStore::kNone;
			std::string wanted;
			if (keep == LockStore::kAll) {
				wanted = marker;
			} else if (keep != LockStore::kNone) {
				wanted = std::format("[{}] ", keep);
			}

			const std::string_view current = text.GetString();
			const auto             oldLength = current.starts_with(marker) ? marker.size() : GetMinimumMarkerLength(current);
			if (current.substr(0, oldLength) != wanted) {
				field.SetMember("text", Value((wanted + std::string(current.substr(oldLength))).c_str()));
				anyMarked = true;
			}

			// See GuardBarterList: the item is not really a favorite.
			if (M == Menu::kBarter && GetBool(entry, "bHeldBack")) {
				auto icon = GetMember(row, "FavoriteIcon_mc");
				if (icon.IsObject()) {
					icon.SetMember("visible", Value(false));
				}
			}
		}
	}

	// Offer only what may go in the quantity window, so "all" means all of the excess.
	void LimitQuantityWindow(const Value& a_window, const Value& a_list)
	{
		if (g_picker.IsActive() || Locks().Size() == 0 || !GetBool(a_window, "visible")) {
			return;
		}
		const auto handle = GetItemHandle(GetMember(a_list, "selectedEntry"));
		const auto excess = handle ? GetExcess(*handle) : std::nullopt;
		auto       slider = GetMember(a_window, "QuantityMeter_mc");
		if (excess && *excess > 0 && GetInteger(slider, "maxValue").value_or(0) > *excess) {
			slider.SetMember("maxValue", Value(*excess));
		}
	}

	// Selling makes the barter menu wait for an inventory update before it accepts another
	// sale. Refusing the sale afterwards would leave it waiting, so stop it up front.
	void GuardBarterList(Value& a_list)
	{
		static bool disabledByUs = false;

		const auto isHeldBack = [](const Value& a_entry) {
			const auto handle = GetItemHandle(a_entry);
			return handle && GetExcess(*handle) == 0u;
		};

		const bool heldBack = isHeldBack(GetMember(a_list, "selectedEntry"));
		if (heldBack) {
			a_list.SetMember("disableSelection", Value(true));
		} else if (disabledByUs) {
			a_list.SetMember("disableSelection", Value(false));
		}
		disabledByUs = heldBack;

		// "Sell all" skips favorites. This only touches the menu's copy of the item data;
		// bHeldBack is our own note that the favorite flag is not genuine.
		static std::uint32_t frame = 0;
		static bool          anyHeldBack = false;
		if ((Locks().Size() == 0 && !anyHeldBack) || frame++ % 10 != 0) {
			return;
		}
		for (std::int64_t i = 0;; ++i) {
			auto entry = CallWithIndex(a_list, "GetDataForEntry", i);
			if (!entry.IsObject()) {
				break;
			}
			const bool flagged = GetBool(entry, "bHeldBack");
			const bool wanted = isHeldBack(entry);
			if (wanted != flagged && (flagged || !GetBool(entry, "bFavorited"))) {
				entry.SetMember("bFavorited", Value(wanted));
				entry.SetMember("bHeldBack", Value(wanted));
				anyHeldBack = true;
			}
		}
	}

	// --- Hook plumbing -----------------------------------------------------

	// Replaces one virtual function, but only if the table belongs to the expected class.
	[[nodiscard]] bool PatchVTable(std::uint64_t a_id, std::string_view a_class, std::uint32_t a_offset, std::size_t a_index, std::uintptr_t a_new, std::uintptr_t& a_original)
	{
		const REL::Relocation<std::uintptr_t> vtable{ REL::ID(a_id) };
		const auto                            locator = reinterpret_cast<const std::uint32_t*>(
            *reinterpret_cast<const std::uintptr_t*>(vtable.address() - sizeof(void*)));
		const auto base = reinterpret_cast<std::uintptr_t>(::GetModuleHandleW(nullptr));
		const auto name = reinterpret_cast<const char*>(base + locator[3] + 0x10);
		if (locator[1] != a_offset || a_class != name) {
			REX::ERROR("Unexpected virtual table {} for {}", a_id, a_class);
			return false;
		}

		// The original must be known before the game can reach the replacement.
		a_original = reinterpret_cast<const std::uintptr_t*>(vtable.address())[a_index];
		REL::WriteSafeData(vtable.address() + a_index * sizeof(void*), a_new);
		return true;
	}

	// IMenu::Advance, called every frame just before the menu's movie advances.
	template <Menu M>
	struct AdvanceHook
	{
		using func_t = void (*)(RE::IMenu*, float, std::uint64_t);
		inline static std::uintptr_t original{ 0 };

		static void Thunk(RE::IMenu* a_menu, float a_delta, std::uint64_t a_arg)
		{
			reinterpret_cast<func_t>(original)(a_menu, a_delta, a_arg);

			const auto press = PollLockKey();
			auto&      menu = a_menu->menuObj;
			auto       list = GetMember(menu, "ItemList_mc");
			if (!list.IsObject()) {
				return;
			}
			const auto window = GetMember(menu, M == Menu::kInventory ? "QuantityMenu_mc" : "ConfirmWindow_mc");
			g_picker.Update(window);
			if (press != Press::kNone) {
				HandlePress<M>(press, menu, list);
			}
			LimitQuantityWindow(window, list);
			if constexpr (M == Menu::kBarter) {
				GuardBarterList(list);
			}
			MarkRows<M>(list);
		}

		[[nodiscard]] static bool Install(std::uint64_t a_vtable, std::string_view a_class)
		{
			return PatchVTable(a_vtable, a_class, 0, 0x0B, reinterpret_cast<std::uintptr_t>(&Thunk), original);
		}
	};

	// The "params" object of a menu event, from which the engine decodes its fields.
	[[nodiscard]] Value GetEventParams(const void* a_event)
	{
		const auto source = *reinterpret_cast<const std::uintptr_t*>(static_cast<const std::byte*>(a_event) + 0x8);
		return GetMember(*reinterpret_cast<const Value*>(source + 0x8), "params");
	}

	// BSTEventSink<T>::ProcessEvent for the event a menu raises to move items. Traits supply
	// the decoded event, the function that decodes it and how many items may really go.
	template <class Traits>
	struct SinkHook
	{
		using func_t = std::uint32_t (*)(void*, const void*, void*);
		inline static std::uintptr_t original{ 0 };

		[[nodiscard]] static typename Traits::Event Decode(const void* a_event)
		{
			using decode_t = void* (*)(void*, const void*);
			static const REL::Relocation<decode_t> decode{ REL::ID(Traits::kDecoder) };

			typename Traits::Event event{};
			decode(&event, a_event);
			return event;
		}

		// Lowers the count inside the event. False if that did not work.
		[[nodiscard]] static bool Reduce(const void* a_event, std::uint32_t a_count)
		{
			auto params = GetEventParams(a_event);
			return params.IsObject() && params.SetMember(Traits::kCountName, Value(a_count)) && Decode(a_event).count == a_count;
		}

		static std::uint32_t Thunk(void* a_sink, const void* a_event, void* a_source)
		{
			const auto event = Decode(a_event);
			if constexpr (requires { event.count; }) {
				if (Traits::kAnswersPicker && g_picker.Consume(event.itemHandle, event.count)) {
					return Traits::kResult;
				}
				const auto allowed = Traits::GetAllowed(event);
				if (allowed < event.count) {
					if (allowed == 0 || !Reduce(a_event, allowed)) {
						REX::INFO("Blocked {}", Traits::kName);
						return Traits::kResult;
					}
					REX::INFO("Reduced {} from {} to {}", Traits::kName, event.count, allowed);
				}
			} else if (Traits::IsRefused(event)) {
				REX::INFO("Blocked {}", Traits::kName);
				return Traits::kResult;
			}
			return reinterpret_cast<func_t>(original)(a_sink, a_event, a_source);
		}

		[[nodiscard]] static bool Install()
		{
			return PatchVTable(Traits::kVTable, Traits::kClass, Traits::kOffset, 1, reinterpret_cast<std::uintptr_t>(&Thunk), original);
		}
	};

	struct DropItem
	{
		struct Event
		{
			std::uint32_t itemHandle;
			std::uint32_t count;
		};
		static constexpr auto          kName = "InventoryMenu_DropItem"sv;
		static constexpr auto          kClass = ".?AVInventoryMenu@@"sv;
		static constexpr std::uint64_t kVTable = 442915;
		static constexpr std::uint32_t kOffset = 336;
		static constexpr std::uint64_t kDecoder = 91696;
		static constexpr std::uint32_t kResult = 1;

		static constexpr auto          kCountName = "uCount"sv;
		static constexpr bool          kAnswersPicker = true;

		static std::uint32_t GetAllowed(const Event& a_event) { return TakeAllowance(a_event.itemHandle, a_event.count); }
	};

	struct TransferItem
	{
		struct Event
		{
			std::uint32_t from;
			std::uint32_t to;
			std::uint32_t count;
			std::uint32_t itemHandle;
			bool          wasRecentlyTransferred;
		};
		static_assert(sizeof(Event) == 0x14);
		static constexpr auto          kName = "ContainerMenu_TransferItem"sv;
		static constexpr auto          kClass = ".?AVContainerMenu@@"sv;
		static constexpr std::uint64_t kVTable = 460143;
		static constexpr std::uint32_t kOffset = 312;
		static constexpr std::uint64_t kDecoder = 113746;
		static constexpr std::uint32_t kResult = 1;

		static constexpr auto          kCountName = "uCount"sv;
		static constexpr bool          kAnswersPicker = true;

		static std::uint32_t GetAllowed(const Event& a_event) { return TakeAllowance(a_event.itemHandle, a_event.count); }
	};

	struct TransferAllResources
	{
		struct Event
		{
			std::uint32_t from;
			std::uint32_t to;
		};
		static constexpr auto          kName = "ContainerMenu_TransferAllResources"sv;
		static constexpr auto          kClass = ".?AVContainerMenu@@"sv;
		static constexpr std::uint64_t kVTable = 460147;
		static constexpr std::uint32_t kOffset = 328;
		static constexpr std::uint64_t kDecoder = 113744;
		static constexpr std::uint32_t kResult = 1;

		// The game moves every resource in one go, so it is all or nothing.
		static bool IsRefused(const Event& a_event) { return Locks().HasResource() && Game::IsPlayer(a_event.from); }
	};

	struct SellItem
	{
		struct Event
		{
			std::uint32_t itemHandle;
			std::uint32_t count;
			bool          fromShip;
		};
		static constexpr auto          kName = "BarterMenu_SellItem"sv;
		static constexpr auto          kClass = ".?AVBarterMenu@@"sv;
		static constexpr std::uint64_t kVTable = 442420;
		static constexpr std::uint32_t kOffset = 376;
		static constexpr std::uint64_t kDecoder = 91366;
		static constexpr std::uint32_t kResult = 0;

		static constexpr auto          kCountName = "uQuantity"sv;
		static constexpr bool          kAnswersPicker = false;

		static std::uint32_t GetAllowed(const Event& a_event) { return a_event.fromShip ? a_event.count : TakeAllowance(a_event.itemHandle, a_event.count); }
	};
}

namespace Hooks
{
	void Install(const std::filesystem::path& a_directory)
	{
		g_settings = Settings::Load(a_directory / "DontTouchMyFavs.ini");
		g_lockFile = a_directory / "DontTouchMyFavs.locks.txt";

		// The refusals go in first. Without all of them an item could look locked and still
		// be lost, so in that case the key and the marker are left out.
		const bool protectedAll =
			SinkHook<DropItem>::Install() &&
			SinkHook<TransferItem>::Install() &&
			SinkHook<TransferAllResources>::Install() &&
			SinkHook<SellItem>::Install();
		const bool installed = protectedAll &&
		                       AdvanceHook<Menu::kBarter>::Install(442428, ".?AVBarterMenu@@") &&
		                       AdvanceHook<Menu::kContainer>::Install(460157, ".?AVContainerMenu@@") &&
		                       AdvanceHook<Menu::kInventory>::Install(442929, ".?AVInventoryMenu@@");

		if (installed) {
			REX::INFO("Ready, lock key is 0x{:02X}", g_settings.lockKey);
		} else {
			REX::ERROR("Item locking is disabled: this game version is not supported");
		}
	}
}
