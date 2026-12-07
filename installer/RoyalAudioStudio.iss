; Inno Setup script (Inno Setup is free). Built by GitHub Actions; see .github/workflows/build.yml
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceExe
  #define SourceExe "..\build\RoyalAudioStudio_artefacts\Release\Royal Audio Studio.exe"
#endif

[Setup]
AppId={{6A1D2C0E-7B53-4C58-9E0B-5F7B0A4F2D11}
AppName=Royal Audio Studio
AppVersion={#AppVersion}
AppPublisher=Royal Audio Studio
DefaultDirName={autopf}\Royal Audio Studio
DefaultGroupName=Royal Audio Studio
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
OutputBaseFilename=RoyalAudioStudio-Setup-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\Royal Audio Studio.exe

[Files]
Source: "{#SourceExe}"; DestDir: "{app}"; Flags: ignoreversion

[Dirs]
; settings, autosave and recovery files live here (the program writes beside itself)
Name: "{app}\RoyalAudioStudioData"; Permissions: users-modify

[Icons]
Name: "{group}\Royal Audio Studio"; Filename: "{app}\Royal Audio Studio.exe"
Name: "{autodesktop}\Royal Audio Studio"; Filename: "{app}\Royal Audio Studio.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked

[Run]
Filename: "{app}\Royal Audio Studio.exe"; Description: "Start Royal Audio Studio"; Flags: nowait postinstall skipifsilent
