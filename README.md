# Dont Touch My Favs

An SFSE plugin for Starfield that adds item locking to inventory and container UI.

## Behavior

- **Locked items remain usable**: Weapons, armor, aids, ammo, and other consumables work normally while locked.
- **Locked items cannot leave the current container**: Transfer and sell actions are blocked for that container.
- **Hold the Lock action**: Set a minimum quantity for the selected stack.
- **Minimum quantity**: Only units above the configured minimum can be taken from the container.

## Controls

- In the full-screen `InventoryMenu` only, press **F** to toggle the selected item lock.
- Hold **F** for 500 ms to set the item's minimum quantity to the currently shown stack quantity.
- F does not activate in `HUDMenu`, quick loot, or in-world overlays.

Locked selected items show **[LOCK]** immediately before their quantity in the inventory row.

## Status

The lock-state core, JSON persistence, and a transfer virtual-function guard are implemented and build successfully with CommonLibSF.

The plugin declares Starfield `1.16.244` compatibility and deliberately disables runtime hooks unless their Address Library layout has been verified.

The Star UI button and hold-to-set-minimum interaction are not yet implemented. They require exact reverse-engineered ContainerMenu/InventoryMenu row and Scaleform symbols for the selected Starfield runtime. The native transfer guard prevents locked-item moves once those runtime lock entries are populated.

## Requirements

- Starfield Script Extender (SFSE)
- Starfield Steam distribution
- Windows 10/11
- Visual Studio 2022 with Desktop development with C++
- CMake 3.26+
- PowerShell
- Vcpkg with `VCPKG_ROOT` set
- Set `SFPath` to the Starfield game folder

## Build

```powershell
.\make-sln-msvc.bat
cmake --build build --config Release
```

## Package for installation

After a successful Release build, create the Starfield mod archive:

```powershell
.\Package-Release.ps1
```

This creates:

- `Package\Data\SFSE\Plugins\DontTouchMyFavs.dll`
- `Package\DontTouchMyFavs.v1.0.4.zip`

UI detection checks for:

- Praxis: `Data/Interface/PraxisUI.ini`
- StarUI: `Data/Interface/StarUI Inventory (default).ini`
- Vanilla: neither interface profile is detected

Install the zip with a mod manager or extract the `Data` folder into the Starfield game directory. SFSE must already be installed.

The template build scripts can deploy or package the plugin when configured according to the build output and `Plugin/dist/rules`.

## Repository layout

- `Plugin/src/`: SFSE plugin entry point and future game hooks
- `Plugin/dist/`: Mod package rules and default configuration
- `Plugin/CMakeLists.txt`: Native build configuration
- `DESIGN.md`: Locking, quantity, and persistence design

## License

The plugin template is distributed under GPL-3.0-or-later with the modding and linking exceptions included in `COPYING` and `EXCEPTIONS`.
