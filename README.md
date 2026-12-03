# eddy-games

Two easter eggs from the EddyFlow GUI as standalone, full-screen games:

- **Flux Run** (`Flux Run/`): a side-scroller across a week of raw eddy covariance data at the Swiss FluxNet sites. Run to the flux tower before the deadline, with a hat on your head and, now and then, the ETHZ rover to ride. Grab the gold key riding on it and you can drive it, right over the data gaps; Space or Esc gets you off, and it trundles away on its own. The levels keep getting harder up to level 16.
- **Despiking Arena** (`Despiking Arena/`): shoot the spike demons before they escape into your w′ series, and when the sonic gets knocked out of level, shoot the spinning axes to rotate the wind.

Both open full-screen, with music while you play and sound effects. F11 switches to a window and back, M mutes the sound, Ctrl+Q quits, and Esc goes back to the menu (or quits from it). In Flux Run, Esc pauses a run, and Q gives up a paused run. In Despiking Arena, a round that ends stays frozen on its last moment, saying why it ended and where your health went, until Esc takes you to the result. Each menu has a How to play box that follows the chosen controls.

## Players and the Top 10

Before playing, type your name, or pick it from the list of earlier players (most recent first). Every round or run is kept, and the game's Top 10 shows each player once, with their best score; the result screen says where you stand. In Flux Run you also pick your runner from five, and where to run: the *Swiss tour* takes you to a different site each level, or pick one site for the whole run. A run can be carried on later: pick your name and press *Continue from level N*, and the same run's entry on the board goes up.

The scores live in `scores.json` beside the exe, so they travel with the portable folder. If that folder is read-only, they go to `%LOCALAPPDATA%\eddy-games\<game>\` instead.

## The Flux Run sites

The levels are played at the eight active [Swiss FluxNet](https://swissfluxnet.ethz.ch/index.php/sites/) sites: Lägeren (CH-LAE), Davos (CH-DAV), Hönggerberg (CH-HON), Alp Weissenstein (CH-AWS), Chamau (CH-CHA), Früebüel (CH-FRU), Oensingen (CH-OE2) and Forel (CH-FOR). At Lägeren and Davos you run through the forest, and now and then at their sub-canopy stations (CH-LAS, CH-DAS) under the trees. Each site has its own country on the horizon and its own danger: cones and beechnuts, rockfall, ice, midges, cows or tractors. From level 7 a winter week under the Hochnebel can turn up at the lowland sites. The ETH main building shows on the horizon about once a level, and in the forest you may meet Globi with his magnifying glass.

## Settings, and playing on your own data

The menu's *Settings* button sets the music and effects volumes. Under *Advanced — data* you can play on a column of your own raw data:

1. Press *Load raw data file…* and choose an ASCII file: CSV, tab- or space-separated, such as an eddy covariance raw data export. Header lines (names, then units) are found by themselves.
2. Pick a column from the list, which shows each one's unit, missing share and range, with a preview of the selected one.

Despiking Arena then draws its line from that column. The spikes it holds become demons, and its missing stretches become drop-outs to fill in. Flux Run makes the wiggles of its ground from the column, while the level layout stays generated so every level can still be cleared. The file is only ever read, never changed; the settings (`settings.ini`, beside the scores) remember its path and reload it at the next start.

## Playing with a Kinect

Both games can also be played with the original Kinect (the Xbox 360 sensor from 2011, or Kinect for Windows v1). Choose **Kinect** under *Controls* on the menu before starting, or start the exe with `--kinect`. In Kinect mode the mouse or movement keys don't control the game. Esc, F11, M and Ctrl+Q still work, and a name still has to be typed before the first round.

**Despiking Arena**
- Point with the hand nearer the sensor to move the cross.
- A quick upward flick of that hand shoots where the cross was.
- Both hands above your head fires the BFG 42.

**Flux Run** (stand 2–3 m back, with your feet in view)
- Before each level, stand still for a moment while the title card calibrates.
- Run in place to run. Run in place while standing left of your spot to run left.
- Jump to jump; a bigger jump goes higher.
- Squat to crouch, or to go down a sampling tube.
- Throw overarm to throw the filter.
- Both hands up pauses and carries on.

**Menus, in both games:** hold both hands above your head for a second to start a round, go to the next level or play again.

The games read the Kinect through [libfreenect](https://github.com/OpenKinect/libfreenect) with its skeleton tracker, which needs no driver from Microsoft. Its DLLs (`freenect.dll`, `freenect_nui.dll` and `libusb-1.0.dll`) and its driver installer ship in each portable folder. Without them, the games fall back to Microsoft's Kinect for Windows Runtime 1.8, if it is installed; with neither, the Kinect option is greyed out.

Setting up a computer, once:
1. Plug the Kinect into its **USB/power adapter**, the adapter into the mains, and the Kinect into a USB port directly on the computer. Some USB 3 controllers handle the Kinect badly; if it misbehaves, try a port on another controller.
2. Run `freenect-driver-install.exe` from the portable folder, as administrator. It gives the Kinect's camera, microphones and motor Windows' own WinUSB driver.
3. Run `freenect-driver-install.exe --fetch-nui-models`. It downloads Microsoft's Kinect Runtime installer and takes out only the body model the skeleton tracker needs (`DATABASE.WSDF`). Microsoft's licence terms for the Runtime apply to it, so it doesn't ship with the games.

Then check it: `FluxRun.exe --kinect-check` (or `DespikingArena.exe --kinect-check`) tracks whoever stands in front of the Kinect for 20 seconds, printing every second where their head, hands, hips and feet are and whether the feet are in view, without opening a window. `--kinect-check 60` runs longer, and `--kinect-record moves.csv` also writes every skeleton to a file. In PowerShell, start a quoted path with `&`, and add `| Out-Host` to see the output:

```powershell
& ".\FluxRun-portable\FluxRun.exe" --kinect-check | Out-Host
```

**Recording movements to tune the gestures.** `FluxRun.exe --kinect-guide` (or `DespikingArena.exe --kinect-guide`) opens a full-screen guide, readable from a few metres, that takes you through each movement the games use: standing still, running on the spot (also to the left), jumping, squatting, throwing, both hands up (held, and quickly), pointing and flicking. For each one it waits until it sees you 2 to 3 m away (with your feet, where they matter), counts down, and calls each repetition ("JUMP!") with a sound; a stick figure shows what the Kinect sees, and a take starts again if it loses you. S skips a movement and Esc stops. Each take goes to its own CSV file, with the moment of each call, in a new folder in `kinect-recordings\` beside the exe (or the folder given after `--kinect-guide`).

Stand 2 to 3 m from the Kinect: closer, your feet and raised hands leave its view and the skeleton gets unsteady. The Kinect line on the menu says when you are too close or too far, and the guide below waits until you are at the right distance. Between the tracker and the games, a filter holds a joint that jumps further than a body can move in one frame, or the end of a limb that suddenly changes length, where it was for that moment, and drops a frame whose torso is badly squashed.

While you play, the tilt motor keeps you in view: your whole body in Flux Run, which needs your feet, and your head, arms and hands in Despiking Arena.

## Building (Windows)

You need a Qt 6 MinGW kit with its MinGW toolchain (from the Qt online installer). CMake is taken from PATH, or else from the kit's `Tools\CMake_64`. Qt Multimedia is not needed: sound goes through [miniaudio](https://miniaud.io), which is in each game's `third_party/`.

```powershell
.\build_fluxrun.ps1
.\build_despiking_arena.ps1
```

Each script builds its game with CMake and assembles a portable folder, `FluxRun-portable\` or `DespikingArena-portable\`. It holds the exe, the Qt runtime that `windeployqt` deploys, the `assets\` folder (music and sound effects) and the licences. Copy that folder anywhere and run the exe. The build and portable folders are ignored by git.

The scripts look for Qt under `C:\Qt` and then `%USERPROFILE%\Qt`. Pass `-QtBin "C:\Qt\6.11.1\mingw_64\bin"` and `-GuiMinGwBin "C:\Qt\Tools\mingw1310_64\bin"` to choose a kit. They also accept `-Configuration Debug`, `-PortableDir`, `-BuildRoot`, `-CMake`, `-KeepBuildArtifacts` and `-SkipBuild`.

For the Kinect, the scripts copy libfreenect's DLLs and driver installer from a libfreenect checkout with a Windows build, by default `..\libfreenect` beside this repository; pass `-Libfreenect` to point elsewhere. Only libfreenect's headers are part of this repository (each game's `third_party\libfreenect\`); without the checkout, the portable folder plays with the Kinect only through Microsoft's runtime. A rebuild keeps the portable folder's `scores.json` and `settings.ini`, and stops if the game is running from it.

`FluxRun.exe --audio-check` (or `DespikingArena.exe --audio-check`) loads every sound and reports what failed, without opening a window.

### Sounds

Each game plays the first `.mp3` in its `assets\` folder as its music. The sound effects in `assets\sfx\` are made by `tools\make_sfx.py` (Python, standard library only); run it again to remake them, or replace any WAV with your own of the same name.

### Tests

The games have unit tests that run without a window or a sensor:
- the Kinect gesture recognisers
- the scoreboard
- the raw data reader, including a read-only load of a real CH-LAE file when the Z: drive is there
- the arena's tilt
- in Flux Run, 600 generated levels, each of which must pass the game's clearability check, with the trouble rising level by level

To run them, configure a game with `-DBUILD_TESTING=ON`, build it, and run `ctest` in the build folder, with the Qt kit's `bin` folder on PATH.

## Licence

Both games, including their images and sound effects, are licensed under the GNU General Public License, version 3 (`LICENSE`, and a copy in each game folder). The exceptions are the music, whose tracks in `assets\` are copyright Suno AI, and Flux Run's picture of Globi (`assets\globi.png`), a character of Globi Verlag; neither is covered by the GPL (see `assets\NOTICE.txt`). The portable folders ship the GPL with the licences of what comes with it: miniaudio, Qt, libfreenect (Apache 2.0; its headers are in each game's `third_party\libfreenect\`) and libusb 1.0.30 (LGPL 2.1, a separate DLL; its source is at https://github.com/libusb/libusb/releases/tag/v1.0.30).
