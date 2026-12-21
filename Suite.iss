#ifndef bin
#define bin "..\pubbin"
#endif
#define DawFile bin + "\Standalone\KingKStudio DAW.exe"
#define HelperFile bin + "\CrownUpdates.exe"
#include "Version.iss"
[Setup]
VersionInfoVersion={#SuiteVersion}.0
AppId=KingKStudio.Suite.Crown.2
AppName=KingKStudio Suite 2
AppVersion={#SuiteVersion}
AppVerName=KingKStudio Suite v{#SuiteVersion} — The Crown Update
AppPublisher=KingKStudio
PrivilegesRequired=lowest
DefaultDirName={localappdata}\KingKStudio\Suite2
DisableDirPage=yes
DisableProgramGroupPage=yes
DefaultGroupName=KingKStudio Suite 2
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
SetupIconFile=branding\KKS.ico
UninstallDisplayIcon={app}\KingKStudio DAW\KingKStudio DAW.exe
CreateUninstallRegKey=not IsProbe
UsePreviousAppDir=no
OutputDir=..\publish
OutputBaseFilename=KingKStudio-Suite-V{#SuiteVersion}
WizardStyle=modern
Compression=lzma2/fast
SolidCompression=no
[Tasks]
Name: desktop; Description: "Create KingKStudio Suite 2 desktop shortcut"
[Files]
Source: "{#bin}\Standalone\KingKStudio DAW.exe"; DestDir: "{app}\KingKStudio DAW"; Flags: ignoreversion
Source: "{#bin}\CrownUpdates.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "Updates\Crown.channel"; DestDir: "{app}"; Flags: ignoreversion
Source: "DAW\PluginPreviews\*"; DestDir: "{app}\KingKStudio DAW\PluginPreviews"; Flags: recursesubdirs ignoreversion
Source: "Catalog.html"; DestDir: "{app}\KingKStudio DAW"; Flags: ignoreversion
Source: "catalog.json"; DestDir: "{app}\KingKStudio DAW"; Flags: ignoreversion
Source: "Expand.md"; DestDir: "{app}\KingKStudio DAW"; Flags: ignoreversion
Source: "branding\Crown.png"; DestDir: "{app}\KingKStudio DAW"; Flags: ignoreversion
Source: "Strings\*"; DestDir: "{app}\KingKStudio DAW\Strings"; Flags: recursesubdirs onlyifdoesntexist
Source: "MIDI\*.mid"; DestDir: "{app}\KingKStudio DAW\KKS Factory 01\MIDI\Crown"; Flags: onlyifdoesntexist
Source: "DAW\KKS Factory 01\*"; DestDir: "{app}\KingKStudio DAW\KKS Factory 01"; Flags: recursesubdirs onlyifdoesntexist
Source: "DAW\FluidR3_GM.sf2"; DestDir: "{app}\KingKStudio DAW"; Flags: onlyifdoesntexist
Source: "KKD\bank\*"; DestDir: "{app}\PrivateRC1Bank"; Flags: onlyifdoesntexist
Source: "Notices\*"; DestDir: "{app}\Notices"; Flags: recursesubdirs ignoreversion
Source: "Kars\Kars-vst.dll"; DestDir: "{app}\VST2"; Flags: ignoreversion
Source: "{#bin}\VST3\mda-vst3.vst3\*"; DestDir: "{app}\VST3\KingKStudio Extras\mda-vst3.vst3"; Flags: recursesubdirs ignoreversion
Source: "README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "INSTALL.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "CHANGELOG.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "LIMITATIONS.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#bin}\Standalone\KingKVox.exe"; DestDir: "{app}\KingKVox"; Flags: ignoreversion
Source: "{#bin}\VST3\KingKVox.vst3\*"; DestDir: "{app}\VST3\KingKVox.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\Standalone\KingKGuitar.exe"; DestDir: "{app}\KingKGuitar"; Flags: ignoreversion
Source: "{#bin}\VST3\KingKGuitar.vst3\*"; DestDir: "{app}\VST3\KingKGuitar.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\Standalone\KingKDrums.exe"; DestDir: "{app}\KingKDrums"; Flags: ignoreversion
Source: "{#bin}\VST3\KingKDrums.vst3\*"; DestDir: "{app}\VST3\KingKDrums.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\CrownGuitar.vst3\*"; DestDir: "{app}\VST3\CrownGuitar.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\CrownBass.vst3\*"; DestDir: "{app}\VST3\CrownBass.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\KingKBass.vst3\*"; DestDir: "{app}\VST3\KingKBass.vst3"; Flags: recursesubdirs ignoreversion
[Icons]
Name: "{userdesktop}\KingKStudio Suite 2"; Filename: "{app}\KingKStudio DAW\KingKStudio DAW.exe"; WorkingDir: "{app}"; Tasks: desktop; Check: not IsProbe
Name: "{group}\KingKStudio Suite 2"; Filename: "{app}\KingKStudio DAW\KingKStudio DAW.exe"; WorkingDir: "{app}"; Check: not IsProbe
[Code]
function IsProbe: Boolean;
begin
  Result := ExpandConstant('{param:KKSQA|0}')='1';
end;
function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := '';
  if CompareText(ExtractFileName(ExpandConstant('{app}')),'Suite2')<>0 then Result:='Choose a separate Suite2 folder.';
  if IsProbe and DirExists(ExpandConstant('{app}')) then Result:='Test destination must be new.';
end;

[Run]
Filename: "{app}\KingKStudio DAW\KingKStudio DAW.exe"; Description: "Run KingKStudio"; Flags: nowait postinstall skipifsilent; Check: not IsProbe
