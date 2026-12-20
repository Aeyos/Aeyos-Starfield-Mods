# Dont Touch My Favs

An SFSE plugin for Starfield that adds item locking to inventory and container UI.

## Behavior

- **Locked items remain usable**: Weapons, armor, aids, ammo, and other consumables work normally while locked.
- **Locked items cannot leave the current container**: Transfer and sell actions are blocked for that container.
- **Hold the Lock action**: Set a minimum quantity for the selected stack.
- **Minimum quantity**: Only units above the configured minimum can be taken from the container.

## Status

This repository is an SFSE/C++ implementation scaffold. Reverse-engineered inventory, container, UI, and transfer hooks still need to be connected to the selected Starfield build. The lock rules and configuration format are being developed in a testable core before game-hook integration.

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

The template build scripts can deploy or package the plugin when configured according to the build output and `Plugin/dist/rules`.

## Repository layout

- `Plugin/src/`: SFSE plugin entry point and future game hooks
- `Plugin/dist/`: Mod package rules and default configuration
- `Plugin/CMakeLists.txt`: Native build configuration
- `DESIGN.md`: Locking, quantity, and persistence design

## License

The plugin template is distributed under GPL-3.0-or-later with the modding and linking exceptions included in `COPYING` and `EXCEPTIONS`.
