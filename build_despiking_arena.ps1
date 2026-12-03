[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug')]
    [string]$Configuration = 'Release',

    [string]$QtBin,
    [string]$QtRoot = 'C:\Qt',
    [string]$GuiMinGwBin,
    [string]$GuiMinGwRoot,
    [string]$CMake,
    [string]$BuildRoot,
    [string]$PortableDir,
    # a libfreenect checkout with a Windows build: its DLLs and driver
    # installer go into the portable folder, for the Kinect
    [string]$Libfreenect,

    [switch]$SkipBuild,
    [switch]$KeepBuildArtifacts
)

# Builds the standalone Despiking Arena and assembles a portable folder:
# DespikingArena-portable\DespikingArena.exe beside the Qt runtime that windeployqt puts
# there. Needs a Qt 6 MinGW kit and the MinGW from its Tools folder; CMake
# is taken from PATH, or else from the kit's Tools\CMake_64.

$ErrorActionPreference = 'Stop'

$GameName = 'Despiking Arena'
$GameSourceFolder = 'Despiking Arena'
$ExeName = 'DespikingArena.exe'
$BuildFolderName = 'despiking-arena'
$PortableFolderName = 'DespikingArena-portable'

function Write-Step {
    param([string]$Message)
    Write-Host ''
    Write-Host "==> $Message"
}

function Resolve-RequiredPath {
    param(
        [string]$Path,
        [string]$Description
    )

    if ([string]::IsNullOrWhiteSpace($Path)) {
        throw "$Description was not provided."
    }

    $resolved = Resolve-Path -LiteralPath $Path -ErrorAction SilentlyContinue
    if (-not $resolved) {
        throw "$Description was not found: $Path"
    }

    return $resolved.ProviderPath
}

function Resolve-RequiredCommand {
    param([string]$Name)

    $command = Get-Command $Name -ErrorAction SilentlyContinue
    if (-not $command) {
        throw "Required command '$Name' was not found. Add it to PATH or pass the relevant explicit path parameter."
    }

    return $command.Source
}

function Test-QtBin {
    param([string]$Path)

    if ([string]::IsNullOrWhiteSpace($Path) -or -not (Test-Path -LiteralPath $Path -PathType Container)) {
        return $false
    }

    $requiredTools = @('qmake.exe', 'windeployqt.exe')
    foreach ($tool in $requiredTools) {
        if (-not (Test-Path -LiteralPath (Join-Path $Path $tool) -PathType Leaf)) {
            return $false
        }
    }

    return $true
}

function Convert-ToVersion {
    param([string]$Text)

    try {
        return [Version]$Text
    }
    catch {
        return [Version]'0.0.0'
    }
}

function Resolve-QtBin {
    param(
        [string]$RequestedQtBin,
        [string]$Root,
        [switch]$UseUserProfileFallback
    )

    if (-not [string]::IsNullOrWhiteSpace($RequestedQtBin)) {
        $resolvedQtBin = Resolve-RequiredPath $RequestedQtBin 'Qt bin directory'
        if (-not (Test-QtBin $resolvedQtBin)) {
            throw "Qt bin directory is missing qmake.exe or windeployqt.exe: $resolvedQtBin"
        }
        return [PSCustomObject]@{
            Bin = $resolvedQtBin
            Root = $Root
        }
    }

    if ([string]::IsNullOrWhiteSpace($Root)) {
        throw 'Qt bin directory was not provided and Qt root was empty. Pass -QtBin, for example -QtBin "C:\Qt\6.11.1\mingw_64\bin".'
    }

    $candidateRoots = @($Root)
    if ($UseUserProfileFallback) {
        $candidateRoots += Join-Path $HOME 'Qt'
    }

    foreach ($candidateRoot in $candidateRoots) {
        if (-not (Test-Path -LiteralPath $candidateRoot -PathType Container)) {
            continue
        }

        $resolvedRoot = (Resolve-Path -LiteralPath $candidateRoot).ProviderPath
        $candidates = Get-ChildItem -LiteralPath $resolvedRoot -Directory -ErrorAction SilentlyContinue |
            ForEach-Object {
                $versionDir = $_
                Get-ChildItem -LiteralPath $versionDir.FullName -Directory -Filter 'mingw*' -ErrorAction SilentlyContinue |
                    ForEach-Object {
                        $binDir = Join-Path $_.FullName 'bin'
                        if (Test-QtBin $binDir) {
                            [PSCustomObject]@{
                                Bin = (Resolve-Path -LiteralPath $binDir).ProviderPath
                                Root = $resolvedRoot
                                VersionText = $versionDir.Name
                                Version = Convert-ToVersion $versionDir.Name
                                IsQt6 = $versionDir.Name -like '6.*'
                                Is64Bit = $_.Name -match '(^|_)64($|_)|64$'
                            }
                        }
                    }
            }

        $selected = $candidates |
            Sort-Object -Property @{ Expression = 'IsQt6'; Descending = $true },
                                  @{ Expression = 'Version'; Descending = $true },
                                  @{ Expression = 'Is64Bit'; Descending = $true },
                                  @{ Expression = 'Bin'; Descending = $false } |
            Select-Object -First 1

        if ($selected) {
            return $selected
        }
    }

    throw "No valid Qt MinGW kit was found with qmake.exe and windeployqt.exe under: $($candidateRoots -join ', '). Pass -QtBin, for example -QtBin `"C:\Qt\6.11.1\mingw_64\bin`"."
}

function Test-MinGwBin {
    param([string]$Path)

    if ([string]::IsNullOrWhiteSpace($Path) -or -not (Test-Path -LiteralPath $Path -PathType Container)) {
        return $false
    }

    $requiredTools = @('mingw32-make.exe', 'gcc.exe', 'g++.exe')
    foreach ($tool in $requiredTools) {
        if (-not (Test-Path -LiteralPath (Join-Path $Path $tool) -PathType Leaf)) {
            return $false
        }
    }

    return $true
}

function Resolve-GuiMinGwBin {
    param(
        [string]$RequestedGuiMinGwBin,
        [string]$Root,
        [string]$QtRootPath
    )

    if (-not [string]::IsNullOrWhiteSpace($RequestedGuiMinGwBin)) {
        $resolvedGuiMinGwBin = Resolve-RequiredPath $RequestedGuiMinGwBin 'GUI MinGW bin directory'
        if (-not (Test-MinGwBin $resolvedGuiMinGwBin)) {
            throw "GUI MinGW bin directory is missing required tools (mingw32-make.exe, gcc.exe, and g++.exe): $resolvedGuiMinGwBin"
        }
        return $resolvedGuiMinGwBin
    }

    if ([string]::IsNullOrWhiteSpace($Root)) {
        $Root = Join-Path $QtRootPath 'Tools'
    }

    if ([string]::IsNullOrWhiteSpace($Root) -or -not (Test-Path -LiteralPath $Root -PathType Container)) {
        throw "GUI MinGW bin directory was not provided and Qt Tools root was not found: $Root. Pass -GuiMinGwBin, for example -GuiMinGwBin `"C:\Qt\Tools\mingw1310_64\bin`"."
    }

    $candidates = Get-ChildItem -LiteralPath $Root -Directory -Filter 'mingw*_64' -ErrorAction SilentlyContinue |
        ForEach-Object {
            $binDir = Join-Path $_.FullName 'bin'
            if (Test-MinGwBin $binDir) {
                $versionText = if ($_.Name -match 'mingw(\d+)') { $Matches[1] } else { '0' }
                [PSCustomObject]@{
                    Bin = (Resolve-Path -LiteralPath $binDir).ProviderPath
                    Version = [int64]$versionText
                    Is64Bit = $_.Name -match '64'
                }
            }
        }

    $selected = $candidates |
        Sort-Object -Property @{ Expression = 'Is64Bit'; Descending = $true },
                              @{ Expression = 'Version'; Descending = $true },
                              @{ Expression = 'Bin'; Descending = $false } |
        Select-Object -First 1

    if (-not $selected) {
        throw "No valid Qt-compatible MinGW toolchain was found under $Root. Pass -GuiMinGwBin, for example -GuiMinGwBin `"C:\Qt\Tools\mingw1310_64\bin`"."
    }

    return $selected.Bin
}

function Resolve-CMakeCommand {
    param(
        [string]$RequestedCMake,
        [string]$QtRootPath
    )

    if (-not [string]::IsNullOrWhiteSpace($RequestedCMake)) {
        return Resolve-RequiredPath $RequestedCMake 'CMake executable'
    }

    $cmakeCommand = Get-Command 'cmake' -ErrorAction SilentlyContinue
    if ($cmakeCommand) {
        return $cmakeCommand.Source
    }

    # the Qt online installer ships one with the kits
    if (-not [string]::IsNullOrWhiteSpace($QtRootPath)) {
        $bundledCMake = Join-Path $QtRootPath 'Tools\CMake_64\bin\cmake.exe'
        if (Test-Path -LiteralPath $bundledCMake -PathType Leaf) {
            return (Resolve-Path -LiteralPath $bundledCMake).ProviderPath
        }
    }

    throw "CMake was not found on PATH or under the Qt Tools folder. Install CMake, add it to PATH, or pass -CMake."
}

function Invoke-LoggedCommand {
    param(
        [string]$FilePath,
        [string[]]$Arguments,
        [string]$WorkingDirectory
    )

    $display = "$FilePath $($Arguments -join ' ')"
    Write-Host $display

    Push-Location $WorkingDirectory
    # a warning on stderr is not a failure; only the exit code counts
    $previousPreference = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        & $FilePath @Arguments 2>&1 | ForEach-Object { Write-Host $_ }
        if ($LASTEXITCODE -ne 0) {
            throw "Command failed with exit code $LASTEXITCODE`: $display"
        }
    }
    finally {
        $ErrorActionPreference = $previousPreference
        Pop-Location
    }
}

function Copy-MissingQtRuntimeDlls {
    param(
        [string]$QtBinDir,
        [string]$PortableRoot,
        [string[]]$DllNames
    )

    foreach ($dllName in $DllNames) {
        $destination = Join-Path $PortableRoot $dllName
        if (Test-Path -LiteralPath $destination -PathType Leaf) {
            continue
        }

        $source = Join-Path $QtBinDir $dllName
        if (Test-Path -LiteralPath $source -PathType Leaf) {
            Write-Host "Copying missing Qt runtime DLL from Qt kit: $dllName"
            Copy-Item -LiteralPath $source -Destination $destination -Force
        }
    }
}

function Assert-PortableQtRuntime {
    param(
        [string]$PortableRoot,
        [string[]]$DllNames
    )

    $missing = @()
    foreach ($dllName in $DllNames) {
        $path = Join-Path $PortableRoot $dllName
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            $missing += $dllName
        }
    }

    $platformPlugin = Join-Path $PortableRoot 'platforms\qwindows.dll'
    if (-not (Test-Path -LiteralPath $platformPlugin -PathType Leaf)) {
        throw "windeployqt did not deploy platforms\qwindows.dll under $PortableRoot. Check that -QtBin points to the same Qt kit used to build $GameName, and that windeployqt.exe belongs to that kit."
    }

    if ($missing.Count -gt 0) {
        throw "Qt runtime deployment is incomplete under $PortableRoot. Missing: $($missing -join ', '). Check that windeployqt.exe belongs to the same Qt kit used to build $GameName."
    }
}

function Get-CMakeCacheValue {
    param(
        [string]$CachePath,
        [string]$Name
    )

    if (-not (Test-Path -LiteralPath $CachePath -PathType Leaf)) {
        return $null
    }

    $escapedName = [regex]::Escape($Name)
    $line = Get-Content -LiteralPath $CachePath |
        Where-Object { $_ -match "^$escapedName(?::[^=]+)?=(.*)$" } |
        Select-Object -First 1

    if ($line -match "^$escapedName(?::[^=]+)?=(.*)$") {
        return $Matches[1]
    }

    return $null
}

function Normalize-CMakePath {
    param([string]$Path)

    if ([string]::IsNullOrWhiteSpace($Path)) {
        return $Path
    }

    return $Path.Replace('/', '\').TrimEnd('\')
}

function Convert-ToCMakePath {
    param([string]$Path)

    if ([string]::IsNullOrWhiteSpace($Path)) {
        return $Path
    }

    return $Path.Replace('\', '/')
}

function Test-CMakePathEquals {
    param(
        [string]$Actual,
        [string]$Expected
    )

    if ([string]::IsNullOrWhiteSpace($Actual) -and [string]::IsNullOrWhiteSpace($Expected)) {
        return $true
    }

    return (Normalize-CMakePath $Actual) -eq (Normalize-CMakePath $Expected)
}

$RepoRoot = (Resolve-Path -LiteralPath (Split-Path -Parent $MyInvocation.MyCommand.Path)).ProviderPath
Write-Host "Build script path: $($MyInvocation.MyCommand.Path)"
Write-Host "Resolved repository root: $RepoRoot"

if ([string]::IsNullOrWhiteSpace($BuildRoot)) {
    $BuildRoot = Join-Path $RepoRoot 'build'
}
else {
    $BuildRoot = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($BuildRoot)
}

if ([string]::IsNullOrWhiteSpace($PortableDir)) {
    $PortableDir = Join-Path $RepoRoot $PortableFolderName
}
else {
    $PortableDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($PortableDir)
}

if ([string]::IsNullOrWhiteSpace($Libfreenect)) {
    $Libfreenect = Join-Path (Split-Path -Parent $RepoRoot) 'libfreenect'
}
else {
    $Libfreenect = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Libfreenect)
}

$GameSourceDir = Resolve-RequiredPath (Join-Path $RepoRoot $GameSourceFolder) "$GameName source directory"
Resolve-RequiredPath (Join-Path $GameSourceDir 'CMakeLists.txt') "$GameName CMakeLists.txt" | Out-Null
Write-Host "Using $GameName source directory: $GameSourceDir"

$OriginalPath = $env:PATH
$QtRootWasProvided = $PSBoundParameters.ContainsKey('QtRoot')
$QtInfo = Resolve-QtBin -RequestedQtBin $QtBin -Root $QtRoot -UseUserProfileFallback:(-not $QtRootWasProvided)
$QtBin = $QtInfo.Bin
$ResolvedQtRoot = $QtInfo.Root
$GuiMinGwBin = Resolve-GuiMinGwBin -RequestedGuiMinGwBin $GuiMinGwBin -Root $GuiMinGwRoot -QtRootPath $ResolvedQtRoot
$cmakeCommand = Resolve-CMakeCommand -RequestedCMake $CMake -QtRootPath $ResolvedQtRoot
$env:PATH = "$QtBin;$GuiMinGwBin;$OriginalPath"
Write-Host "Using Qt bin directory: $QtBin"
Write-Host "Using MinGW bin directory: $GuiMinGwBin"
Write-Host "Using CMake: $cmakeCommand"

$QtPrefixPath = (Resolve-Path -LiteralPath (Join-Path $QtBin '..')).ProviderPath
$windeployqtCommand = Join-Path $QtBin 'windeployqt.exe'
$cxxCompiler = Join-Path $GuiMinGwBin 'g++.exe'
$makeProgram = Join-Path $GuiMinGwBin 'mingw32-make.exe'
Resolve-RequiredPath $windeployqtCommand 'windeployqt executable' | Out-Null

$GameBuildDir = Join-Path $BuildRoot ("$BuildFolderName-" + $Configuration.ToLowerInvariant())
$GameExe = Join-Path $GameBuildDir $ExeName

try {
    if (-not $SkipBuild) {
        Write-Step "Building $GameName"

        # a cache made with another kit or compiler would quietly keep using it
        $cachePath = Join-Path $GameBuildDir 'CMakeCache.txt'
        if (Test-Path -LiteralPath $cachePath -PathType Leaf) {
            $cacheIsStale =
                (-not (Test-CMakePathEquals -Actual (Get-CMakeCacheValue -CachePath $cachePath -Name 'CMAKE_PREFIX_PATH') -Expected $QtPrefixPath)) -or
                (-not (Test-CMakePathEquals -Actual (Get-CMakeCacheValue -CachePath $cachePath -Name 'CMAKE_CXX_COMPILER') -Expected $cxxCompiler)) -or
                (-not (Test-CMakePathEquals -Actual (Get-CMakeCacheValue -CachePath $cachePath -Name 'CMAKE_MAKE_PROGRAM') -Expected $makeProgram))

            if ($cacheIsStale) {
                Write-Host "Discarding stale $GameName CMake build cache: $GameBuildDir"
                Remove-Item -LiteralPath $GameBuildDir -Recurse -Force
            }
        }

        New-Item -ItemType Directory -Force -Path $GameBuildDir | Out-Null

        Invoke-LoggedCommand -FilePath $cmakeCommand -Arguments @(
            '-S', (Convert-ToCMakePath $GameSourceDir),
            '-B', (Convert-ToCMakePath $GameBuildDir),
            '-G', 'MinGW Makefiles',
            "-DCMAKE_PREFIX_PATH=$(Convert-ToCMakePath $QtPrefixPath)",
            "-DCMAKE_CXX_COMPILER=$(Convert-ToCMakePath $cxxCompiler)",
            "-DCMAKE_MAKE_PROGRAM=$(Convert-ToCMakePath $makeProgram)",
            "-DCMAKE_BUILD_TYPE=$Configuration",
            "-DLIBFREENECT_ROOT=$(Convert-ToCMakePath $Libfreenect)"
        ) -WorkingDirectory $RepoRoot
        Invoke-LoggedCommand -FilePath $cmakeCommand -Arguments @(
            '--build', (Convert-ToCMakePath $GameBuildDir),
            '--config', $Configuration,
            '--parallel'
        ) -WorkingDirectory $RepoRoot
    }
    else {
        Write-Step "Skipping $GameName build"
    }

    Resolve-RequiredPath $GameExe "$GameName executable" | Out-Null

    Write-Step "Assembling portable $GameName folder"

    # a fresh folder each time, so nothing from an older kit lingers; but
    # never under a game still running from it, and the players' scores and
    # settings, which live in it, are kept
    $running = @(Get-Process -ErrorAction SilentlyContinue | Where-Object {
        $_.Path -and $_.Path.StartsWith($PortableDir, [System.StringComparison]::OrdinalIgnoreCase)
    })
    if ($running.Count -gt 0) {
        throw "$ExeName is running from $PortableDir. Close it and build again."
    }
    $kept = @{}
    foreach ($name in @('scores.json', 'settings.ini')) {
        $file = Join-Path $PortableDir $name
        if (Test-Path -LiteralPath $file) {
            $kept[$name] = [System.IO.File]::ReadAllBytes($file)
        }
    }
    # and the Kinect recordings made with --kinect-guide: copied aside first,
    # so they survive even a build that fails halfway
    $recordings = Join-Path $PortableDir 'kinect-recordings'
    $recordingsAside = Join-Path $BuildRoot "$PortableFolderName-kinect-recordings"
    $hasRecordings = Test-Path -LiteralPath $recordings -PathType Container
    if ($hasRecordings) {
        if (Test-Path -LiteralPath $recordingsAside) {
            Remove-Item -LiteralPath $recordingsAside -Recurse -Force
        }
        New-Item -ItemType Directory -Force -Path $BuildRoot | Out-Null
        Copy-Item -LiteralPath $recordings -Destination $recordingsAside -Recurse -Force
    }
    if (Test-Path -LiteralPath $PortableDir) {
        Remove-Item -LiteralPath $PortableDir -Recurse -Force
    }
    New-Item -ItemType Directory -Force -Path $PortableDir | Out-Null
    foreach ($name in $kept.Keys) {
        [System.IO.File]::WriteAllBytes((Join-Path $PortableDir $name), $kept[$name])
    }
    if ($hasRecordings) {
        Copy-Item -LiteralPath $recordingsAside -Destination $recordings -Recurse -Force
        Remove-Item -LiteralPath $recordingsAside -Recurse -Force
        Write-Host "Kept the Kinect recordings in $recordings"
    }

    $portableExe = Join-Path $PortableDir $ExeName
    Copy-Item -LiteralPath $GameExe -Destination $portableExe -Force

    $windeployqtConfig = if ($Configuration -eq 'Debug') { '--debug' } else { '--release' }
    Invoke-LoggedCommand -FilePath $windeployqtCommand -Arguments @(
        $windeployqtConfig,
        '--compiler-runtime',
        '--no-translations',
        $portableExe
    ) -WorkingDirectory $PortableDir

    $qtDllSuffix = if ($Configuration -eq 'Debug') { 'd' } else { '' }
    $requiredQtDlls = @(
        "Qt6Core$qtDllSuffix.dll",
        "Qt6Gui$qtDllSuffix.dll",
        "Qt6Widgets$qtDllSuffix.dll"
    )
    Copy-MissingQtRuntimeDlls -QtBinDir $QtBin -PortableRoot $PortableDir -DllNames $requiredQtDlls
    Assert-PortableQtRuntime -PortableRoot $PortableDir -DllNames $requiredQtDlls

    # the music and the sound effects, read from beside the exe
    $AssetsDir = Resolve-RequiredPath (Join-Path $GameSourceDir 'assets') "$GameName assets folder"
    Copy-Item -LiteralPath $AssetsDir -Destination (Join-Path $PortableDir 'assets') -Recurse -Force
    $portableMusic = @(Get-ChildItem -LiteralPath (Join-Path $PortableDir 'assets') -File -Filter '*.mp3')
    if ($portableMusic.Count -eq 0) {
        throw "No music (.mp3) was found in $AssetsDir."
    }
    $portableEffects = @(Get-ChildItem -LiteralPath (Join-Path $PortableDir 'assets\sfx') -File -Filter '*.wav' -ErrorAction SilentlyContinue)
    if ($portableEffects.Count -eq 0) {
        throw "No sound effects were found in $AssetsDir\sfx. Run tools\make_sfx.py to make them."
    }
    Write-Host "Packaged music: $($portableMusic[0].Name), and $($portableEffects.Count) sound effects"

    # the licences: the game under the GPLv3, and what it ships with
    Copy-Item -LiteralPath (Resolve-RequiredPath (Join-Path $GameSourceDir 'LICENSE') "$GameName licence") -Destination (Join-Path $PortableDir 'LICENSE.txt') -Force
    $PortableLicensesDir = Join-Path $PortableDir 'licenses'
    New-Item -ItemType Directory -Force -Path $PortableLicensesDir | Out-Null
    Copy-Item -LiteralPath (Resolve-RequiredPath (Join-Path $GameSourceDir 'third_party\miniaudio\LICENSE') 'miniaudio licence') -Destination (Join-Path $PortableLicensesDir 'miniaudio-LICENSE.txt') -Force
    $qtLicense = if (-not [string]::IsNullOrWhiteSpace($ResolvedQtRoot)) { Join-Path $ResolvedQtRoot 'Licenses\LICENSE' } else { $null }
    if ($qtLicense -and (Test-Path -LiteralPath $qtLicense -PathType Leaf)) {
        Copy-Item -LiteralPath $qtLicense -Destination (Join-Path $PortableLicensesDir 'Qt-LICENSE.txt') -Force
    }
    else {
        Write-Warning "Qt's licence file was not found under the Qt root; the portable folder ships without it."
    }
    $noticeFile = Join-Path $GameSourceDir 'assets\NOTICE.txt'
    if (Test-Path -LiteralPath $noticeFile -PathType Leaf) {
        Copy-Item -LiteralPath $noticeFile -Destination (Join-Path $PortableLicensesDir 'music-NOTICE.txt') -Force
    }

    # the Kinect through libfreenect: its DLLs beside the exe, and its driver
    # installer, which also fetches Microsoft's body model on each machine
    $libfreenectDirs = @(
        (Join-Path $Libfreenect 'build-release\lib\Release'),
        (Join-Path $Libfreenect 'build-release\bin\Release'),
        (Join-Path $Libfreenect '_deps\libusb\build\v145\x64\Release\dll')
    )
    $libfreenectFiles = @{}
    foreach ($name in @('freenect.dll', 'freenect_nui.dll', 'libusb-1.0.dll', 'freenect-driver-install.exe')) {
        foreach ($dir in $libfreenectDirs) {
            $candidate = Join-Path $dir $name
            if (Test-Path -LiteralPath $candidate -PathType Leaf) {
                $libfreenectFiles[$name] = $candidate
                break
            }
        }
    }
    $libusbLicense = Join-Path $Libfreenect '_deps\libusb\COPYING'
    if ($libfreenectFiles.Count -eq 4 -and (Test-Path -LiteralPath $libusbLicense -PathType Leaf)) {
        foreach ($file in $libfreenectFiles.Values) {
            Copy-Item -LiteralPath $file -Destination $PortableDir -Force
        }
        Copy-Item -LiteralPath (Join-Path $GameSourceDir 'third_party\libfreenect\APACHE20') -Destination (Join-Path $PortableLicensesDir 'libfreenect-APACHE20.txt') -Force
        Copy-Item -LiteralPath (Join-Path $GameSourceDir 'third_party\libfreenect\CONTRIB') -Destination (Join-Path $PortableLicensesDir 'libfreenect-CONTRIB.txt') -Force
        Copy-Item -LiteralPath $libusbLicense -Destination (Join-Path $PortableLicensesDir 'libusb-COPYING.txt') -Force
        Write-Host "Packaged libfreenect for the Kinect, from $Libfreenect"
    }
    else {
        Write-Warning "libfreenect's DLLs, driver installer or libusb's licence were not all found under $Libfreenect; the portable folder plays with the Kinect only through the Kinect for Windows Runtime. Pass -Libfreenect to point at a libfreenect checkout with a Windows build."
    }

    Write-Step 'Portable build complete'
    Write-Host "Portable folder: $PortableDir"
    Write-Host "Do not launch $ExeName from the build folder unless the Qt runtime DLLs are on PATH."

    if (-not $KeepBuildArtifacts -and -not $SkipBuild) {
        Write-Step 'Cleaning transient build folder'
        if (Test-Path -LiteralPath $GameBuildDir -PathType Container) {
            Remove-Item -LiteralPath $GameBuildDir -Recurse -Force
        }
        if ((Test-Path -LiteralPath $BuildRoot -PathType Container) -and
            -not (Get-ChildItem -LiteralPath $BuildRoot -Force | Select-Object -First 1)) {
            Remove-Item -LiteralPath $BuildRoot -Force
        }
    }

    Write-Host ''
    Write-Host "Your portable $GameName executable is: $portableExe"
}
finally {
    $env:PATH = $OriginalPath
}
