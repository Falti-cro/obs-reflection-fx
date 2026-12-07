#define MyAppName "OBS Reflection Filter"
#ifndef MyAppVersion
  #define MyAppVersion "0.0.1"
#endif

[Setup]
AppId={{B1E2A6C4-7F31-4E95-9A2D-6C8F3B1A5D70}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher=Falti-cro
AppPublisherURL=https://github.com/Falti-cro/OBS-Reflection-Filter
DefaultDirName={autopf}\obs-studio
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
DisableDirPage=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
WizardStyle=modern
Uninstallable=yes
OutputDir=installer-output
OutputBaseFilename=OBS-Reflection-Filter-Setup-{#MyAppVersion}
Compression=lzma2
SolidCompression=yes
SetupLogging=yes

[Files]
Source: "stage\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
