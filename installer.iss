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
; Detect the registered OBS installation, but let the user confirm/change it.
DefaultDirName={code:GetOBSDir}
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
Source: "stage\\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

; Remove only the plugin files from the incorrectly nested path created by
; earlier installer versions. Do not remove any other OBS files.
[InstallDelete]
Type: filesandordirs; Name: "{app}\\obs-studio\\data\\obs-plugins\\obs-reflection-filter"

[Code]
function IsOBSInstallDir(const Dir: string): Boolean;
begin
  Result :=
    FileExists(AddBackslash(Dir) + 'bin\\64bit\\obs64.exe') or
    FileExists(AddBackslash(Dir) + 'bin\\obs64.exe');
end;

function GetOBSDir(Param: string): string;
var
  Dir: string;
begin
  Result := ExpandConstant('{autopf}\\obs-studio');

  if RegQueryStringValue(HKLM64,
       'Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\OBS Studio_is1',
       'InstallLocation', Dir) and IsOBSInstallDir(Dir) then
  begin
    Result := Dir;
    exit;
  end;

  if RegQueryStringValue(HKCU,
       'Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\OBS Studio_is1',
       'InstallLocation', Dir) and IsOBSInstallDir(Dir) then
  begin
    Result := Dir;
    exit;
  end;

  if RegQueryStringValue(HKLM,
       'Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\OBS Studio_is1',
       'InstallLocation', Dir) and IsOBSInstallDir(Dir) then
  begin
    Result := Dir;
    exit;
  end;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;

  if CurPageID = wpSelectDir then
  begin
    if not IsOBSInstallDir(WizardDirValue) then
    begin
      MsgBox(
        'The selected folder does not look like an OBS Studio installation.' +
        #13#10 + #13#10 +
        'Select the OBS folder containing bin\\64bit\\obs64.exe.',
        mbError, MB_OK);
      Result := False;
    end;
  end;
end;
