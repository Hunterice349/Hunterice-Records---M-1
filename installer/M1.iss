#define MyAppName "Hunterice Records M-1"
#define MyAppVersion "0.1.0"
#define MyAppPublisher "Hunterice Records"
#define MyAppId "{{A4B5A12E-2C9F-4F85-9B22-0C1D8A7E11F0}"
#ifndef PluginSource
  #define PluginSource GetEnv("PLUGIN_SOURCE")
#endif

[Setup]
AppId={#MyAppId}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={code:GetDefaultDir}
DisableDirPage=no
UsePreviousAppDir=no
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
OutputDir=..\package
OutputBaseFilename=Hunterice-Records-M1-Setup-Windows-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
Uninstallable=yes
UninstallDisplayName={#MyAppName}

[Files]
Source: "{#PluginSource}\*"; DestDir: "{app}\Hunterice Records M-1.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Code]
function GetDefaultDir(Param: string): string;
var
  Drive: Char;
begin
  for Drive := 'D' to 'Z' do
  begin
    if DirExists(Drive + ':\') then
    begin
      Result := Drive + ':\VST3';
      exit;
    end;
  end;
  { Fallback only for display. The validation below will reject C:. }
  Result := ExpandConstant('{userdocs}\M-1-VST3');
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  InstallPath: String;
  DriveLetter: String;
  DriveCode: Integer;
begin
  Result := True;
  if CurPageID = wpSelectDir then
  begin
    InstallPath := Trim(WizardForm.DirEdit.Text);
    if Length(InstallPath) < 3 then
    begin
      MsgBox('Choose a folder on a drive other than C:.', mbError, MB_OK);
      Result := False;
      exit;
    end;

    DriveLetter := Uppercase(Copy(InstallPath, 1, 1));
    DriveCode := Ord(DriveLetter[1]);
    if (Copy(InstallPath, 2, 1) <> ':') or (DriveCode < Ord('D')) or (DriveCode > Ord('Z')) then
    begin
      MsgBox('M-1 must be installed on a drive from D: to Z:. Drive C: and network-only paths are not allowed.', mbError, MB_OK);
      Result := False;
      exit;
    end;

    if not DirExists(DriveLetter + ':\') then
    begin
      MsgBox('The selected drive is not available. Connect the drive and choose another folder.', mbError, MB_OK);
      Result := False;
      exit;
    end;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := '';
  if Length(Trim(WizardDirValue)) < 3 then
    Result := 'Choose an installation folder on a drive other than C:'
  else if Copy(Trim(WizardDirValue), 2, 1) <> ':' then
    Result := 'Choose a local drive folder on a drive other than C:'
  else
  begin
    if (Ord(Uppercase(Copy(Trim(WizardDirValue), 1, 1))[1]) < Ord('D')) or
       (Ord(Uppercase(Copy(Trim(WizardDirValue), 1, 1))[1]) > Ord('Z')) then
      Result := 'Choose an installation folder on a drive from D: to Z:.';
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    MsgBox('M-1 was installed on the selected drive.' + #13#10 + #13#10 + 'Important: because this is a custom VST3 location, add the folder containing "Hunterice Records M-1.vst3" to your DAW VST3 scan paths, then rescan plugins. Some DAWs only scan standard VST3 folders automatically.', mbInformation, MB_OK);
end;
