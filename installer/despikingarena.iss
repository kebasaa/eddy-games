; The Windows installer of Despiking Arena, for Inno Setup 6:
;   iscc /DAppVersion=1.0.0 installer\despikingarena.iss
; It packs the portable folder that build_despiking_arena.ps1 makes into
; dist\DespikingArena-Setup-<version>.exe. The game goes into the player's own
; programs folder, so installing and updating need no administrator. The
; game's update starts this installer with /SILENT, and it starts the game
; again when it is done. The scores and settings live in the player's own
; folder (%LOCALAPPDATA%\eddy-games\Despiking Arena), where updates and
; uninstalling leave them.

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\DespikingArena-portable"
#endif

[Setup]
; never change it: it is how an update finds the installed game
AppId={{837113C9-3595-4B56-85E6-8AF34026E459}
AppName=Despiking Arena
AppVersion={#AppVersion}
AppVerName=Despiking Arena {#AppVersion}
AppPublisher=kebasaa
AppPublisherURL=https://github.com/kebasaa/eddy-games
AppSupportURL=https://github.com/kebasaa/eddy-games/issues
AppUpdatesURL=https://github.com/kebasaa/eddy-games/releases
DefaultDirName={autopf}\Despiking Arena
DisableProgramGroupPage=yes
DisableDirPage=auto
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=DespikingArena-Setup-{#AppVersion}
SetupIconFile=..\Despiking Arena\packaging\despikingarena.ico
UninstallDisplayIcon={app}\DespikingArena.exe
UninstallDisplayName=Despiking Arena
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Excludes: "scores.json,settings.ini"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Despiking Arena"; Filename: "{app}\DespikingArena.exe"
Name: "{autodesktop}\Despiking Arena"; Filename: "{app}\DespikingArena.exe"; Tasks: desktopicon

[Run]
; asked at the end of a normal install; after an update (silent), at once
Filename: "{app}\DespikingArena.exe"; Description: "{cm:LaunchProgram,Despiking Arena}"; Flags: nowait postinstall skipifsilent
Filename: "{app}\DespikingArena.exe"; Flags: nowait; Check: WizardSilent
