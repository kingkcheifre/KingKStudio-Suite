#ifndef bin
#ifdef ReleaseStage
#define bin GetEnv("KKS_STAGE")
#else
#ifdef MaintenancePatch
#define bin GetEnv("KKS_STAGE")
#else
#define bin "..\pubbin"
#endif
#endif
#endif
#define DawFile bin + "\Standalone\KingKStudio DAW.exe"
#define HelperFile bin + "\CrownUpdates.exe"
#include "Version.iss"
[Setup]
VersionInfoVersion={#SuiteVersion}.0
AppId=KingKStudio.Suite.Crown.2
AppName=KingKStudio 3
AppVersion={#SuiteVersion}
AppVerName=KingKStudio 3
AppPublisher=KingKStudio
PrivilegesRequired=lowest
DefaultDirName={localappdata}\KingKStudio\Suite2
DisableDirPage=yes
DisableProgramGroupPage=yes
DefaultGroupName=KingKStudio 3
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
SetupIconFile=branding\KKS.ico
UninstallDisplayIcon={app}\KingKStudio DAW\KingKStudio DAW.exe
CreateUninstallRegKey=not IsProbe
UsePreviousAppDir=no
OutputDir=..\publish
OutputBaseFilename=KingKStudio-3.0.10-Windows-Setup
WizardStyle=modern
Compression=lzma2/fast
SolidCompression=no
DiskSpanning=yes
DiskSliceSize=1900000000
[Tasks]
Name: desktop; Description: "Create KingKStudio 3 desktop shortcut"
[Files]
#ifdef WorkflowPatch
Source: "{#bin}\Standalone\KingKStudio DAW.exe"; DestDir: "{app}\KingKStudio DAW"; Flags: ignoreversion
#ifdef FinalPatch
Source: "KKD\bank\CrocellKit\*"; DestDir: "{app}\PrivateRC1Bank\CrocellKit"; Flags: recursesubdirs onlyifdoesntexist
Source: "KKD\notices\CrocellKit.txt"; DestDir: "{app}\Notices\Drums"; Flags: ignoreversion
Source: "{#bin}\Standalone\KingKDrums.exe"; DestDir: "{app}\KingKDrums"; Flags: ignoreversion
Source: "{#bin}\VST3\KingKDrums.vst3\*"; DestDir: "{app}\VST3\KingKDrums.vst3"; Flags: recursesubdirs ignoreversion
#else
#ifdef CorrectivePatch
Source: "{#bin}\Standalone\KingKDrums.exe"; DestDir: "{app}\KingKDrums"; Flags: ignoreversion
Source: "{#bin}\VST3\KingKDrums.vst3\*"; DestDir: "{app}\VST3\KingKDrums.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\KingKBass.vst3\*"; DestDir: "{app}\VST3\KingKBass.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\CrownBass.vst3\*"; DestDir: "{app}\VST3\CrownBass.vst3"; Flags: recursesubdirs ignoreversion
Source: "KKD\bank\NakedMetal\*"; DestDir: "{app}\PrivateRC1Bank\NakedMetal"; Flags: recursesubdirs ignoreversion
Source: "KKD\notices\NakedMetal.txt"; DestDir: "{app}\Notices\Drums"; Flags: ignoreversion
#else
#ifdef MaintenancePatch
Source: "{#bin}\VST3\KingKDrums.vst3\*"; DestDir: "{app}\VST3\KingKDrums.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\KingKGuitar.vst3\*"; DestDir: "{app}\VST3\KingKGuitar.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\KingKBass.vst3\*"; DestDir: "{app}\VST3\KingKBass.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\KingKVox.vst3\*"; DestDir: "{app}\VST3\KingKVox.vst3"; Flags: recursesubdirs ignoreversion
#endif
#endif
#endif
Source: "{#bin}\CrownUpdates.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "Updates\Crown.channel"; DestDir: "{app}"; Flags: ignoreversion
#ifdef MaintenancePatch
Source: "RELEASE-3.0.10.md"; DestDir: "{app}"; Flags: ignoreversion
#else
Source: "RELEASE-3.0.10.md"; DestDir: "{app}"; Flags: ignoreversion
#endif
#else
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
Source: "KKD\bank\NakedMetal\*"; DestDir: "{app}\PrivateRC1Bank\NakedMetal"; Flags: recursesubdirs ignoreversion
Source: "KKD\bank\NakedSplash\*"; DestDir: "{app}\PrivateRC1Bank\NakedSplash"; Flags: recursesubdirs ignoreversion
Source: "KKD\bank\MuldjordProduction\*"; DestDir: "{app}\PrivateRC1Bank\MuldjordProduction"; Flags: recursesubdirs ignoreversion
Source: "KKD\bank\MuldjordKit3\*"; DestDir: "{app}\PrivateRC1Bank\MuldjordKit3"; Flags: recursesubdirs ignoreversion
Source: "KKD\bank\CrocellKit\*"; DestDir: "{app}\PrivateRC1Bank\CrocellKit"; Flags: recursesubdirs onlyifdoesntexist
Source: "KKD\notices\CrocellKit.txt"; DestDir: "{app}\Notices\Drums"; Flags: ignoreversion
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
Source: "Media\LAME-3.100-x64\*"; DestDir: "{app}\KingKStudio DAW\LAME-3.100-x64"; Flags: onlyifdoesntexist
Source: "DAW\notices\*"; DestDir: "{app}\Notices\DAW"; Flags: recursesubdirs ignoreversion
Source: "KKD\notices\*"; DestDir: "{app}\Notices\Drums"; Flags: recursesubdirs ignoreversion
Source: "KKG\licenses\*"; DestDir: "{app}\Notices\Guitar"; Flags: recursesubdirs ignoreversion
Source: "Kars\notices\*"; DestDir: "{app}\Notices\Kars"; Flags: recursesubdirs ignoreversion
Source: "Space\..\Notices\Media.md"; DestDir: "{app}\Notices"; Flags: ignoreversion
Source: "{#bin}\VST3\Crown Compressor.vst3\*"; DestDir: "{app}\VST3\Crown Compressor.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\Crown Reverb.vst3\*"; DestDir: "{app}\VST3\Crown Reverb.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\Crown Delay.vst3\*"; DestDir: "{app}\VST3\Crown Delay.vst3"; Flags: recursesubdirs ignoreversion
#ifdef MaintenancePatch
Source: "RELEASE-3.0.10.md"; DestDir: "{app}"; Flags: ignoreversion
#else
Source: "RELEASE-3.0.10.md"; DestDir: "{app}"; Flags: ignoreversion
#endif
Source: "RELEASE-3.0.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "docs\kingkstudio3\*"; DestDir: "{app}\docs\kingkstudio3"; Flags: recursesubdirs ignoreversion
#endif
[Icons]
Name: "{userdesktop}\KingKStudio 3"; Filename: "{app}\KingKStudio DAW\KingKStudio DAW.exe"; WorkingDir: "{app}"; Tasks: desktop; Check: not IsProbe
Name: "{group}\KingKStudio 3"; Filename: "{app}\KingKStudio DAW\KingKStudio DAW.exe"; WorkingDir: "{app}"; Check: not IsProbe
[Code]
function IsProbe: Boolean;
begin
  Result := ExpandConstant('{param:KKSQA|0}')='1';
end;
function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := '';
#ifdef WorkflowPatch
  if not FileExists(ExpandConstant('{app}\KingKStudio DAW\KingKStudio DAW.exe')) then Result:='An existing KingKStudio installation is required.';
#endif
  if CompareText(ExtractFileName(ExpandConstant('{app}')),'Suite2')<>0 then Result:='Choose a separate Suite2 folder.';
  if IsProbe and DirExists(ExpandConstant('{app}')) then Result:='Test destination must be new.';
end;

[Run]
Filename: "{app}\KingKStudio DAW\KingKStudio DAW.exe"; Description: "Run KingKStudio"; Flags: nowait postinstall skipifsilent; Check: not IsProbe
