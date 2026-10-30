# eddy-games

Two easter eggs from the EddyFlow GUI as standalone, full-screen games:

- **Flux Run** (`Flux Run/`): a side-scroller across a week of raw eddy covariance data.
- **Despiking Arena** (`Despiking Arena/`): shoot the spike demons before they escape into your w′ series.

Both open full-screen. F11 switches to a window and back, Ctrl+Q quits, and Esc goes back to the menu (or quits from it). In Flux Run, Esc pauses a run, and Q gives up a paused run.

## Building (Windows)

You need a Qt 6 MinGW kit with its MinGW toolchain (from the Qt online installer). CMake is taken from PATH, or else from the kit's `Tools\CMake_64`.

```powershell
.\build_fluxrun.ps1
.\build_despiking_arena.ps1
```

Each script builds its game with CMake and assembles a portable folder, `FluxRun-portable\` or `DespikingArena-portable\`, holding the exe and the Qt runtime that `windeployqt` deploys. Copy that folder anywhere and run the exe. The build and portable folders are ignored by git.

The scripts look for Qt under `C:\Qt` and then `%USERPROFILE%\Qt`. Pass `-QtBin "C:\Qt\6.11.1\mingw_64\bin"` and `-GuiMinGwBin "C:\Qt\Tools\mingw1310_64\bin"` to choose a kit. They also accept `-Configuration Debug`, `-PortableDir`, `-BuildRoot`, `-CMake`, `-KeepBuildArtifacts` and `-SkipBuild`.
