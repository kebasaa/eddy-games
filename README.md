# eddy-games

Two easter eggs from the EddyFlow GUI as standalone, full-screen games:

- **Flux Run** (`Flux Run/`): a side-scroller across a week of raw eddy covariance data at the Swiss FluxNet sites. Run to the flux tower before the deadline, with a hat on your head and, now and then, the ETHZ rover to ride. Grab the gold key riding on it and you can drive it, right over the data gaps; Space or Esc gets you off, and it trundles away on its own. The levels keep getting harder up to level 16.
- **Despiking Arena** (`Despiking Arena/`): shoot the evil spikes before they escape into your w′ series, and when the sonic gets knocked out of level, shoot the spinning axes to rotate the wind.

Both open full-screen, with music while you play and sound effects. F11 switches to a window and back, M mutes the sound, Ctrl+Q quits, and Esc goes back to the menu (or quits from it). In both games, P or Esc pauses; P or a click carries on, and Q or Esc ends the run or round. In Despiking Arena, a round that ends stays frozen on its last moment, saying why it ended and where your health went, until Esc takes you to the result. Each menu has a How to play box.

## Players and the Top 10

Before playing, type your name, or pick it from the list of earlier players (most recent first). Every round or run is kept, and the game's Top 10 shows each player once, with their best score; the result screen says where you stand. In Flux Run you also pick your runner from seven, and where to run: the *Swiss tour* takes you to a different site each level, or pick one site for the whole run. A run can be carried on later: pick your name and press *Continue from level N*, and the same run's entry on the board goes up.

The scores live in `scores.json` beside the exe, so they travel with the portable folder. An installed game, or one whose folder is read-only, keeps them in the player's own folder instead: `%LOCALAPPDATA%\eddy-games\<game>\` on Windows, `~/Library/Application Support/eddy-games/<game>/` on macOS and `~/.local/share/eddy-games/<game>/` on Linux. Updating or removing the game leaves them there.

## The Flux Run sites

The levels are played at the eight active [Swiss FluxNet](https://swissfluxnet.ethz.ch/index.php/sites/) sites: Lägeren (CH-LAE), Davos (CH-DAV), Hönggerberg (CH-HON), Alp Weissenstein (CH-AWS), Chamau (CH-CHA), Früebüel (CH-FRU), Oensingen (CH-OE2) and Forel (CH-FOR). At Lägeren and Davos you run through the forest, and now and then at their sub-canopy stations (CH-LAS, CH-DAS) under the trees. Each site has its own country on the horizon and its own danger: cones and beechnuts, rockfall, ice, midges, cows or tractors. From level 7 a winter week under the Hochnebel can turn up at the lowland sites. The ETH main building shows on the horizon about once a level.

## Settings, and playing on your own data

The menu's *Settings* button sets the music and effects volumes. Under *Advanced — data* you can play on a column of your own raw data:

1. Press *Load raw data file…* and choose an ASCII file: CSV, tab- or space-separated, such as an eddy covariance raw data export. Header lines (names, then units) are found by themselves.
2. Pick a column from the list, which shows each one's unit, missing share and range, with a preview of the selected one.

Despiking Arena then draws its line from that column. The spikes it holds become evil spikes, and its missing stretches become drop-outs to fill in. Flux Run makes the wiggles of its ground from the column, while the level layout stays generated so every level can still be cleared. The file is only ever read, never changed; the settings (`settings.ini`, beside the scores) remember its path and reload it at the next start.

## Installing

Each [release](https://github.com/kebasaa/eddy-games/releases) has both games for four systems:

- **Windows:** `FluxRun-Setup-<version>.exe` and `DespikingArena-Setup-<version>.exe`. The game installs for you alone, so no administrator is needed, with an entry in the Start menu (and on the desktop if you like). Windows may warn that the installer is from an unknown publisher: *More info*, then *Run anyway*.
- **macOS** (12 or newer, Apple silicon or Intel): `<Game>-<version>-macOS.dmg`. Open it and drag the game onto *Applications*. The game is not signed, so the first time, right-click it in Applications and choose *Open*, then *Open* again.
- **Ubuntu** (24.04 or newer): `<game>_<version>_ubuntu-24.04_amd64.deb`, installed with `sudo apt install ./fluxrun_….deb`. It uses Ubuntu's own Qt.
- **Fedora:** `<game>-<version>.fc<NN>.x86_64.rpm`, installed with `sudo dnf install ./fluxrun-….rpm`. It uses Fedora's own Qt.

On Linux the games are called `fluxrun` and `despikingarena`, and they are in the applications menu.

### Updates

Each game looks for a newer release when it starts, and asks before doing anything. On Windows, *Update* downloads the new installer, which replaces the game and starts it again. On macOS and Linux, it opens the release's page, for you to download it. Without a network, or if GitHub cannot be reached, the game says nothing. *Settings* has a box to turn the check off.

## Releasing

GitHub builds and tests both games on Windows, macOS, Ubuntu and Fedora on every push to `main` and every pull request (`.github/workflows/build.yml`); the installers and packages of each build can be downloaded from the run's page for two weeks. To make a release, tag the commit with its version and push the tag:

```powershell
git tag v1.0.0
git push origin v1.0.0
```

The build then makes a GitHub release of that version, with the eight files above, and the games already installed offer it. A tag with a hyphen, such as `v1.1.0-rc1`, makes a pre-release instead, which the games do not offer: a way to try the installers first. The update check needs the repository to be public.

The Windows installers are made with [Inno Setup](https://jrsoftware.org/isinfo.php) from `installer\fluxrun.iss` and `installer\despikingarena.iss`, out of the portable folders: with Inno Setup installed, `iscc /DAppVersion=1.0.0 installer\fluxrun.iss` puts one in `dist\`. On Linux and macOS, CMake's `install` and CPack make the packages.

## Building (Windows)

You need a Qt 6 MinGW kit with its MinGW toolchain (from the Qt online installer). CMake is taken from PATH, or else from the kit's `Tools\CMake_64`. Qt Multimedia is not needed: sound goes through [miniaudio](https://miniaud.io), which is in each game's `third_party/`.

```powershell
.\build_fluxrun.ps1
.\build_despiking_arena.ps1
```

Each script builds its game with CMake and assembles a portable folder, `FluxRun-portable\` or `DespikingArena-portable\`. It holds the exe, the Qt runtime that `windeployqt` deploys, the `assets\` folder (music and sound effects) and the licences. Copy that folder anywhere and run the exe. The build and portable folders are ignored by git.

The scripts look for Qt under `C:\Qt` and then `%USERPROFILE%\Qt`. Pass `-QtBin "C:\Qt\6.11.1\mingw_64\bin"` and `-GuiMinGwBin "C:\Qt\Tools\mingw1310_64\bin"` to choose a kit. They also accept `-Configuration Debug`, `-PortableDir`, `-BuildRoot`, `-CMake`, `-KeepBuildArtifacts` and `-SkipBuild`.

A rebuild keeps the portable folder's `scores.json` and `settings.ini`, and stops if the game is running from it. `-Version 1.2.0` sets the version the game reports and compares with the releases; without it, the version is the one in each `CMakeLists.txt` (1.0.0).

`FluxRun.exe --audio-check` (or `DespikingArena.exe --audio-check`) loads every sound and reports what failed, or that there is no sound output, without opening a window. The games look for a sound output every second, so one that is plugged in or switched to while a game is open gets the sound.

### Sounds

Each game plays the first `.mp3` in its `assets\` folder as its music. The sound effects in `assets\sfx\` are made by `tools\make_sfx.py` (Python, standard library only); run it again to remake them, or replace any WAV with your own of the same name.

### Tests

The games have unit tests that run without a window:
- the music, which must start again after every stop (it plays very quietly, and is skipped without a sound output)
- the scoreboard
- the raw data reader, including a read-only load of a real CH-LAE file when the Z: drive is there
- the arena's tilt
- in Flux Run, 600 generated levels, each of which must pass the game's clearability check, with the trouble rising level by level

To run them, configure a game with `-DBUILD_TESTING=ON`, build it, and run `ctest` in the build folder, with the Qt kit's `bin` folder on PATH.

## Licence

Both games, including their images and sound effects, are licensed under the GNU General Public License, version 3 (`LICENSE`, and a copy in each game folder). The exception is the music: the tracks in `assets\` are copyright Suno AI and not covered by the GPL (see `assets\NOTICE.txt`). The portable folders ship the GPL with the licences of what comes with it: miniaudio and Qt.
