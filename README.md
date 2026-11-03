# eddy-games

Two easter eggs from the EddyFlow GUI as standalone, full-screen games:

- **Flux Run** (`Flux Run/`): a side-scroller across a week of raw eddy covariance data.
- **Despiking Arena** (`Despiking Arena/`): shoot the spike demons before they escape into your w′ series.

Both open full-screen. F11 switches to a window and back, Ctrl+Q quits, and Esc goes back to the menu (or quits from it). In Flux Run, Esc pauses a run, and Q gives up a paused run.

## Playing with a Kinect

Both games can also be played with the original Kinect (the Xbox 360 sensor from 2011, or Kinect for Windows v1). Choose **Kinect** under *Controls* on the menu before starting, or start the exe with `--kinect`. In Kinect mode the mouse or movement keys don't control the game. Esc, F11 and Ctrl+Q still work.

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

What you need:
- An Xbox 360 Kinect needs its **USB/power adapter**. A USB 2.0 port is the safest choice; some USB 3 controllers don't work with it.
- The **Kinect for Windows Runtime 1.8** (free, from Microsoft). The games load its `Kinect10.dll` at runtime, so building them doesn't need it. Without it, the Kinect option is greyed out.

## Building (Windows)

You need a Qt 6 MinGW kit with its MinGW toolchain (from the Qt online installer). CMake is taken from PATH, or else from the kit's `Tools\CMake_64`.

```powershell
.\build_fluxrun.ps1
.\build_despiking_arena.ps1
```

Each script builds its game with CMake and assembles a portable folder, `FluxRun-portable\` or `DespikingArena-portable\`, holding the exe and the Qt runtime that `windeployqt` deploys. Copy that folder anywhere and run the exe. The build and portable folders are ignored by git.

The scripts look for Qt under `C:\Qt` and then `%USERPROFILE%\Qt`. Pass `-QtBin "C:\Qt\6.11.1\mingw_64\bin"` and `-GuiMinGwBin "C:\Qt\Tools\mingw1310_64\bin"` to choose a kit. They also accept `-Configuration Debug`, `-PortableDir`, `-BuildRoot`, `-CMake`, `-KeepBuildArtifacts` and `-SkipBuild`.

The Kinect gesture recognisers have unit tests that run without a sensor. To run them, configure a game with `-DBUILD_TESTING=ON`, build it, and run `ctest` in the build folder, with the Qt kit's `bin` folder on PATH.
