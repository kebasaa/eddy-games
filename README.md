# eddy-games

Two easter eggs from the EddyFlow GUI as standalone, full-screen games:

- **Flux Run** (`Flux Run/`): a side-scroller across a week of raw eddy covariance data at the Swiss FluxNet sites. Run to the flux tower before the deadline, with a hat on your head and, now and then, the ETHZ rover to ride. Grab the gold key riding on it and you can drive it, right over the data gaps; Space or Esc gets you off, and it trundles away on its own. The levels keep getting harder up to level 16.
- **Despiking Arena** (`Despiking Arena/`): shoot the spike demons before they escape into your w′ series, and when the sonic gets knocked out of level, shoot the spinning axes to rotate the wind.

**Eddy Games** (`Eddy Games/`) is a menu to pick one of them from. It starts the chosen game and is back in front when you close that game, so you can pick the other one, or *Exit* to leave entirely.

Both games open full-screen, with music while you play and sound effects. F11 switches to a window and back, M mutes the sound, Ctrl+Q quits, and Esc goes back to the menu (or quits from it). In Flux Run, Esc pauses a run, and Q gives up a paused run. In Despiking Arena, a round that ends stays frozen on its last moment, saying why it ended and where your health went, until Esc takes you to the result. Each game's menu has a How to play box. Started from the Eddy Games menu, a game's *Quit* button is called *Pick another game*; like Esc on the game's menu or Ctrl+Q, it leads back there.

## Players and the Top 10

Before playing, type your name, or pick it from the list of earlier players (most recent first). Every round or run is kept, and the game's Top 10 shows each player once, with their best score; the result screen says where you stand. In Flux Run you also pick your runner from five, and where to run: the *Swiss tour* takes you to a different site each level, or pick one site for the whole run. A run can be carried on later: pick your name and press *Continue from level N*, and the same run's entry on the board goes up.

The scores live in `scores.json` beside the exe, so they travel with the portable folder. If that folder is read-only, they go to `%LOCALAPPDATA%\eddy-games\<game>\` instead.

## The Flux Run sites

The levels are played at the eight active [Swiss FluxNet](https://swissfluxnet.ethz.ch/index.php/sites/) sites: Lägeren (CH-LAE), Davos (CH-DAV), Hönggerberg (CH-HON), Alp Weissenstein (CH-AWS), Chamau (CH-CHA), Früebüel (CH-FRU), Oensingen (CH-OE2) and Forel (CH-FOR). At Lägeren and Davos you run through the forest, and now and then at their sub-canopy stations (CH-LAS, CH-DAS) under the trees. Each site has its own country on the horizon and its own danger: cones and beechnuts, rockfall, ice, midges, cows or tractors. From level 7 a winter week under the Hochnebel can turn up at the lowland sites. The ETH main building shows on the horizon about once a level.

## Settings, and playing on your own data

The menu's *Settings* button sets the music and effects volumes. Under *Advanced — data* you can play on a column of your own raw data:

1. Press *Load raw data file…* and choose an ASCII file: CSV, tab- or space-separated, such as an eddy covariance raw data export. Header lines (names, then units) are found by themselves.
2. Pick a column from the list, which shows each one's unit, missing share and range, with a preview of the selected one.

Despiking Arena then draws its line from that column. The spikes it holds become demons, and its missing stretches become drop-outs to fill in. Flux Run makes the wiggles of its ground from the column, while the level layout stays generated so every level can still be cleared. The file is only ever read, never changed; the settings (`settings.ini`, beside the scores) remember its path and reload it at the next start.

## Building (Windows)

You need a Qt 6 MinGW kit with its MinGW toolchain (from the Qt online installer). CMake is taken from PATH, or else from the kit's `Tools\CMake_64`. Qt Multimedia is not needed: sound goes through [miniaudio](https://miniaud.io), which is in each game's `third_party/`.

For everything in one folder, the menu with both games:

```powershell
.\build_eddy_games.ps1
```

This makes `EddyGames-portable\`: start `EddyGames.exe` in it. Each game sits in a folder of its own there, and can still be started by itself. The first time, the games take over the scores and settings from `FluxRun-portable\` and `DespikingArena-portable\`, if you have them; after that, each folder keeps its own.

For one game on its own, without the menu:

```powershell
.\build_fluxrun.ps1
.\build_despiking_arena.ps1
```

Each of these builds its game with CMake and assembles a portable folder, `FluxRun-portable\` or `DespikingArena-portable\`. It holds the exe, the Qt runtime that `windeployqt` deploys, the `assets\` folder (music and sound effects) and the licences. Copy that folder anywhere and run the exe. The build and portable folders are ignored by git.

The scripts look for Qt under `C:\Qt` and then `%USERPROFILE%\Qt`. Pass `-QtBin "C:\Qt\6.11.1\mingw_64\bin"` and `-GuiMinGwBin "C:\Qt\Tools\mingw1310_64\bin"` to choose a kit. They also accept `-Configuration Debug`, `-PortableDir`, `-BuildRoot`, `-CMake`, `-KeepBuildArtifacts` and `-SkipBuild`.

A rebuild keeps the `scores.json` and `settings.ini` in the portable folders, and stops if a game or the menu is running from them.

`FluxRun.exe --audio-check` (or `DespikingArena.exe --audio-check`) loads every sound and reports what failed, or that there is no sound output, without opening a window. The games look for a sound output every second, so one that is plugged in or switched to while a game is open gets the sound.

### Sounds

Each game plays the first `.mp3` in its `assets\` folder as its music. The sound effects in `assets\sfx\` are made by `tools\make_sfx.py` (Python, standard library only); run it again to remake them, or replace any WAV with your own of the same name.

### Tests

The menu and the games have unit tests that run without a window:
- the menu: starting a game, coming back from it, and exiting
- the music, which must start again after every stop (it plays very quietly, and is skipped without a sound output)
- the scoreboard
- the raw data reader, including a read-only load of a real CH-LAE file when the Z: drive is there
- the arena's tilt
- in Flux Run, 600 generated levels, each of which must pass the game's clearability check, with the trouble rising level by level

To run them, configure the menu or a game with `-DBUILD_TESTING=ON`, build it, and run `ctest` in the build folder, with the Qt kit's `bin` folder on PATH.

## Licence

Both games and the menu, including their images and sound effects, are licensed under the GNU General Public License, version 3 (`LICENSE`, and a copy in each source folder). The exception is the music: the tracks in `assets\` are copyright Suno AI and not covered by the GPL (see `assets\NOTICE.txt`). The portable folders ship the GPL with the licences of what comes with it: miniaudio and Qt.
