#define Repo GetEnv("KKS_REPO")
#define Stage GetEnv("KKS_FLAC_STAGE")
#define Tool GetEnv("KKS_ASSET_TOOL")
[Setup]
AppId=KingKStudio.Factory.Muldjord
AppName=KingKStudio Muldjord Factory Library
AppVersion=1.0.0
PrivilegesRequired=lowest
DefaultDirName={localappdata}\KingKStudio\Suite2
DisableDirPage=yes
DisableProgramGroupPage=yes
UsePreviousAppDir=no
Uninstallable=no
CreateUninstallRegKey=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Compression=lzma2/fast
SolidCompression=no
DiskSpanning=yes
DiskSliceSize=1900000000
OutputBaseFilename=KingKStudio-Factory-Muldjord-1.0.0-Setup
[Files]
Source: "{#Repo}\KKD\bank\MuldjordKit3\*"; DestDir: "{app}\PrivateRC1Bank\MuldjordKit3"; Flags: recursesubdirs onlyifdoesntexist
Source: "{#Repo}\KKD\bank\MuldjordProduction\*"; DestDir: "{app}\PrivateRC1Bank\MuldjordProduction"; Excludes: "*.kkdp"; Flags: recursesubdirs onlyifdoesntexist
Source: "{#Stage}\*"; DestDir: "{tmp}\KKDFactory\Profiles"; Flags: recursesubdirs nocompression
Source: "{#Tool}"; DestDir: "{tmp}\KKDFactory"; DestName: "KKDAssetTool.exe"
[Code]
var RestoreFailed: Boolean;
function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := '';
  if (CompareText(ExtractFileName(ExpandConstant('{app}')), 'Suite2') <> 0) or
     not FileExists(ExpandConstant('{app}\Crown.channel')) then
    Result := 'An identified KingKStudio Suite2 installation is required.';
end;
procedure CurStepChanged(CurStep: TSetupStep);
var Code: Integer;
begin
  if CurStep = ssPostInstall then begin
    if not Exec(ExpandConstant('{tmp}\KKDFactory\KKDAssetTool.exe'),
      ExpandConstant('"{tmp}\KKDFactory\Profiles" "{app}\PrivateRC1Bank\MuldjordProduction"'),
      '', SW_HIDE, ewWaitUntilTerminated, Code) then begin
      RestoreFailed := True;
      Log('Unable to start factory restoration: ' + SysErrorMessage(Code));
    end else if Code <> 0 then begin
      RestoreFailed := True;
      Log('Factory restoration failed with exit code ' + IntToStr(Code));
    end;
    if RestoreFailed then
      SuppressibleMsgBox('Factory restoration failed. Existing differing files were preserved.',
        mbError, MB_OK, IDOK);
  end;
end;
function GetCustomSetupExitCode: Integer;
begin
  if RestoreFailed then Result := 1 else Result := 0;
end;