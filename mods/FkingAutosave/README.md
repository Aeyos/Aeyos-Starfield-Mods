# F-king AUTOSAVE!

An SFSE plugin for Starfield that saves your game every 2 minutes of play, and keeps a save from every hour of play forever.

## What it does

- **Every 2 minutes of play time** it saves to `FAS Auto - <name> (<level>) - <play time> - <location>`, for example `FAS Auto - Aeyos (12) - 1h24m10s - New Atlantis`.
- **10 of these are kept for each character.** When an 11th is written, the oldest one is deleted.
- **Every hour of play time** it saves to `FAS - <name> (<level>) - <hours>h00m00s - <location>`, for example `FAS - Aeyos (10) - 1h00m00s - Atlantis`, then `FAS - Aeyos (13) - 2h00m00s - Kreet`. These are never deleted.

Play time is the one the game shows for each save, so it does not count time spent on the main menu.

It saves in combat too. It waits while saving is a bad idea: on the main menu, during loading screens and fades, in character creation, during the credits, and while you are dead. A save that is due then is made as soon as that is over.

After you load a save, the 2 minutes start again, so loading does not save straight away. If you load a save from before an hour mark and play past it again, the new hourly save gets ` (2)` added to its name instead of replacing the first one.

### What it never touches

Only files whose names start with `FAS Auto - <name> (` are ever deleted, and only the oldest beyond the number you keep. The game's own saves, your manual saves and the hourly `FAS - ...` saves are never deleted.

### Things to know

- File names cannot hold `: < > " / \ | ? *` or letters outside basic English. Those become `_`, so `Élena` becomes `_lena`.
- Two characters with the same name share their 10 rolling saves.
- A save of a few MB per hour of play adds up: 100 hours is roughly 600 MB of hourly saves.

## Installation

Requires Starfield **1.16.244**, [SFSE](https://sfse.silverlock.org/) 0.2.21 or later and the Address Library for that version. Install the zip with a mod manager, or extract its `Data` folder into the game folder.

Change the timing in `Data/SFSE/Plugins/FkingAutosave.ini`:

| Setting | Default | |
| --- | --- | --- |
| `iIntervalMinutes` | `2` | Minutes of play time between autosaves |
| `iKeepAutosaves` | `10` | Autosaves kept for each character |
| `iMilestoneMinutes` | `60` | Minutes of play time between saves that are kept forever, `0` for none |
| `sSaveFolder` | empty | The save folder, if the game does not use `Documents\My Games\Starfield\Saves` |

If something does not work, look at `Documents/My Games/Starfield/SFSE/Logs/FkingAutosave.log`. It should say `Ready`, then `Saving ...` for each save.

## Building

See the [build instructions](../../README.md#building) at the root of the repository.

```powershell
.\Package-Release.ps1 -Mod FkingAutosave           # builds, tests and writes Package\FkingAutosave.v<version>.zip
```

| File | Purpose |
| --- | --- |
| `src/Autosaver.cpp` | Checks four times a second whether a save is due, asks for it, and deletes old autosaves once it is written |
| `src/Schedule.h` | When a save is due, from play time alone |
| `src/SaveNames.cpp` | The file names, and which autosaves to delete |
| `src/Game.cpp` | Play time, level, name and location, and the request to save |
| `src/Settings.cpp` | The `.ini` |

`Game.cpp` uses addresses and offsets specific to 1.16.244. The save goes through the game's own `SaveGame` console command; the plugin checks that the command is the one it was made for before using it, and if it is not, it logs an error and does not save.

## License

GPL-3.0-or-later with the modding and linking exceptions in [COPYING](../../COPYING) and [EXCEPTIONS](../../EXCEPTIONS).
