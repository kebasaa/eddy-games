; The Windows installer of Flux Run, for Inno Setup 6:
;   iscc /DAppVersion=1.0.0 installer\fluxrun.iss
; It packs the portable folder that build_fluxrun.ps1 makes into
; dist\FluxRun-Setup-<version>.exe. The game goes into the player's own
; programs folder, so installing and updating need no administrator. The
; game's update starts this installer with /SILENT, and it starts the game
; again when it is done. The scores and settings live in the player's own
; folder (%LOCALAPPDATA%\eddy-games\Flux Run), where updates and
; uninstalling leave them.

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\FluxRun-portable"
#endif

[Setup]
; never change it: it is how an update finds the installed game
AppId={{0ABDB09A-D281-43AA-8C01-B478D5F17911}
AppName=Flux Run
AppVersion={#AppVersion}
AppVerName=Flux Run {#AppVersion}
AppPublisher=kebasaa
AppPublisherURL=https://github.com/kebasaa/eddy-games
AppSupportURL=https://github.com/kebasaa/eddy-games/issues
AppUpdatesURL=https://github.com/kebasaa/eddy-games/releases
DefaultDirName={autopf}\Flux Run
DisableProgramGroupPage=yes
DisableDirPage=auto
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=FluxRun-Setup-{#AppVersion}
SetupIconFile=..\Flux Run\packaging\fluxrun.ico
UninstallDisplayIcon={app}\FluxRun.exe
UninstallDisplayName=Flux Run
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
Name: "{autoprograms}\Flux Run"; Filename: "{app}\FluxRun.exe"
Name: "{autodesktop}\Flux Run"; Filename: "{app}\FluxRun.exe"; Tasks: desktopicon

[Run]
; asked at the end of a normal install; after an update (silent), at once
Filename: "{app}\FluxRun.exe"; Description: "{cm:LaunchProgram,Flux Run}"; Flags: nowait postinstall skipifsilent
Filename: "{app}\FluxRun.exe"; Flags: nowait; Check: WizardSilent
