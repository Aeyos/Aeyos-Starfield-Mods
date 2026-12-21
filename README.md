# Dont Touch My Favs

An SFSE plugin for Starfield with PraxisUI: press a key to lock an item so you cannot drop, store or sell it by accident, or to always keep a minimum amount of it.

## Usage

Highlight an item in the inventory, a container, your ship's cargo or at a vendor:

- **Tap F** to lock it. It gets an `[L]` in front of its name. Tap again to unlock it, or to remove a minimum.
- **Hold F** to set a minimum. Choose the amount in the quantity window and confirm; nothing is dropped or moved. The item then shows the amount, such as `[20]`. With fewer than 5 of an item, and at a vendor, there is no window and the amount you have is used.

Locked items cannot be dropped, stored or sold. With a minimum, only the excess can go: "all" means everything above the minimum.

- "Sell all" and "Store all" follow the same rules.
- "Store all resources" does nothing if any resource has a lock or minimum, because the game moves them in one go.
- You can still equip, use and consume everything.

A lock applies to the kind of item, so it covers all copies, and it is shared by all characters and saves. It protects what you carry: you can take locked items out of a container or ship, and selling straight from your ship's cargo is not blocked.

## Installation

Requires Starfield **1.16.244**, [SFSE](https://sfse.silverlock.org/), the Address Library for that version, and PraxisUI. Install the zip with a mod manager, or extract its `Data` folder into the game folder.

Change the key or the marker in `Data/SFSE/Plugins/DontTouchMyFavs.ini`. Locks are stored next to it in `DontTouchMyFavs.locks.txt`.

If something does not work, look at `Documents/My Games/Starfield/SFSE/Logs/DontTouchMyFavs.log`. It should say `Ready`.

## Building

Requires Visual Studio 2022 or later with the C++ workload, and [xmake](https://xmake.io) 3.0.9 or later.

```powershell
git submodule update --init --recursive
.\Package-Release.ps1                      # builds and writes Package\DontTouchMyFavs.v<version>.zip
xmake build tests; xmake run tests         # offline tests
```

| File | Purpose |
| --- | --- |
| `Plugin/src/Hooks.cpp` | The lock key, the row marker, the minimum window, and limiting drop, transfer and sell |
| `Plugin/src/Allowance.h` | How many of an item may leave |
| `Plugin/src/Game.cpp` | Item handle and form ID lookups |
| `Plugin/src/LockStore.cpp` | The list of locked items and its file |
| `Plugin/src/Settings.cpp` | The `.ini` |

The hooks use addresses specific to 1.16.244. A game update needs a new build with the IDs in `Hooks.cpp` and `Game.cpp` checked again. Each virtual table is verified before it is patched; if one does not match, the plugin logs an error and locking stays off.

## License

GPL-3.0-or-later with the modding and linking exceptions in `COPYING` and `EXCEPTIONS`.
