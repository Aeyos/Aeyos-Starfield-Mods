# Starfield mods

SFSE plugins for Starfield 1.16.244, each released on its own.

| Mod | What it does |
| --- | --- |
| [Dont Touch My Favs](mods/DontTouchMyFavs/README.md) | Lock items so you cannot drop, store or sell them by accident, or keep a minimum amount of them |
| [F-king AUTOSAVE!](mods/FkingAutosave/README.md) | Save every 2 minutes of play, keeping the last 10, plus a save from every hour of play kept forever |

## Building

Requires Visual Studio 2022 or later with the C++ workload, and [xmake](https://xmake.io) 3.0.9 or later.

```powershell
git submodule update --init --recursive     # CommonLibSF, the only submodule
.\Package-Release.ps1 -Mod FkingAutosave    # builds, tests and writes Package\<Mod>.v<version>.zip
xmake build -g tests                        # all offline tests; run one with: xmake run FkingAutosaveTests
```

| Folder | Contents |
| --- | --- |
| `mods/<Mod>/` | One mod: its source, `.ini`, `README.md`, and `xmake.lua` with its version |
| `shared/` | Code every mod uses: reading the `.ini` and finding the plugin's folder |
| `tests/` | Offline tests, one file per mod |
| `extern/CommonLibSF-Modern/` | The library for talking to the game, as a git submodule |

To add a mod, create `mods/<Mod>/xmake.lua` with a plugin target using the `mod.plugin` rule and a `<Mod>Tests` target using `mod.tests`; the root `xmake.lua` picks it up. Add its name to the list in `Package-Release.ps1`.

Each mod is versioned on its own: release tags are `<mod>-v<version>`, such as `fas-v1.0.0` or `dtmf-v2.1.0`.

## License

GPL-3.0-or-later with the modding and linking exceptions in `COPYING` and `EXCEPTIONS`.
