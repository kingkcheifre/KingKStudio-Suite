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
OutputBaseFilename=KingKStudio-3.0.12-Core-Setup
WizardStyle=modern
Compression=lzma2/fast
SolidCompression=no
DiskSpanning=no
DiskSliceSize=1900000000
[Tasks]
Name: desktop; Description: "Create KingKStudio 3 desktop shortcut"
[Files]
#ifdef WorkflowPatch
Source: "{#bin}\Standalone\KingKStudio DAW.exe"; DestDir: "{app}\KingKStudio DAW"; Flags: ignoreversion
#ifdef FinalPatch
Source: "KKD\bank\CrocellKit\index.json"; DestDir: "{app}\KingKDrums\ExpansionMetadata"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "KKD\bank\CrocellKit\integrity.json"; DestDir: "{app}\KingKDrums\ExpansionMetadata"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "KKD\ExpansionCatalog.json"; DestDir: "{app}\KingKDrums\ExpansionMetadata"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "KKD\notices\CrocellKit.txt"; DestDir: "{app}\Notices\Drums"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "{#bin}\Standalone\KingKDrums.exe"; DestDir: "{app}\KingKDrums"; Flags: ignoreversion
Source: "{#bin}\VST3\KingKDrums.vst3\*"; DestDir: "{app}\VST3\KingKDrums.vst3"; Flags: recursesubdirs ignoreversion
#else
#ifdef CorrectivePatch
Source: "{#bin}\Standalone\KingKDrums.exe"; DestDir: "{app}\KingKDrums"; Flags: ignoreversion
Source: "{#bin}\VST3\KingKDrums.vst3\*"; DestDir: "{app}\VST3\KingKDrums.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\KingKBass.vst3\*"; DestDir: "{app}\VST3\KingKBass.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\CrownBass.vst3\*"; DestDir: "{app}\VST3\CrownBass.vst3"; Flags: recursesubdirs ignoreversion
Source: "KKD\bank\NakedMetal\*"; DestDir: "{app}\PrivateRC1Bank\NakedMetal"; Flags: recursesubdirs ignoreversion; Check: NeedsStaticUpdate
Source: "KKD\notices\NakedMetal.txt"; DestDir: "{app}\Notices\Drums"; Flags: ignoreversion; Check: NeedsStaticUpdate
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
Source: "Updates\Crown.channel"; DestDir: "{app}"; Flags: ignoreversion; Check: NeedsStaticUpdate
#ifdef MaintenancePatch
Source: "RELEASE-3.0.12.md"; DestDir: "{app}"; Flags: ignoreversion; Check: NeedsStaticUpdate
#else
Source: "RELEASE-3.0.12.md"; DestDir: "{app}"; Flags: ignoreversion; Check: NeedsStaticUpdate
#endif
#else
Source: "{#bin}\Standalone\KingKStudio DAW.exe"; DestDir: "{app}\KingKStudio DAW"; Flags: ignoreversion
Source: "{#bin}\CrownUpdates.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "Updates\Crown.channel"; DestDir: "{app}"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "DAW\PluginPreviews\*"; DestDir: "{app}\KingKStudio DAW\PluginPreviews"; Flags: recursesubdirs onlyifdoesntexist
Source: "Catalog.html"; DestDir: "{app}\KingKStudio DAW"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "catalog.json"; DestDir: "{app}\KingKStudio DAW"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "Expand.md"; DestDir: "{app}\KingKStudio DAW"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "branding\Crown.png"; DestDir: "{app}\KingKStudio DAW"; Flags: onlyifdoesntexist
Source: "Strings\*"; DestDir: "{app}\KingKStudio DAW\Strings"; Flags: recursesubdirs onlyifdoesntexist
Source: "MIDI\*.mid"; DestDir: "{app}\KingKStudio DAW\KKS Factory 01\MIDI\Crown"; Flags: onlyifdoesntexist
Source: "DAW\KKS Factory 01\*"; DestDir: "{app}\KingKStudio DAW\KKS Factory 01"; Flags: recursesubdirs onlyifdoesntexist
Source: "DAW\FluidR3_GM.sf2"; DestDir: "{app}\KingKStudio DAW"; Flags: onlyifdoesntexist
Source: "KKD\bank\NakedMetal\*"; DestDir: "{app}\PrivateRC1Bank\NakedMetal"; Flags: recursesubdirs ignoreversion; Check: NeedsStaticUpdate
Source: "KKD\bank\NakedSplash\*"; DestDir: "{app}\PrivateRC1Bank\NakedSplash"; Flags: recursesubdirs ignoreversion; Check: NeedsStaticUpdate
Source: "KKD\bank\CrocellKit\index.json"; DestDir: "{app}\KingKDrums\ExpansionMetadata"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "KKD\bank\CrocellKit\integrity.json"; DestDir: "{app}\KingKDrums\ExpansionMetadata"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "KKD\ExpansionCatalog.json"; DestDir: "{app}\KingKDrums\ExpansionMetadata"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "KKD\notices\CrocellKit.txt"; DestDir: "{app}\Notices\Drums"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "Notices\*"; DestDir: "{app}\Notices"; Flags: recursesubdirs ignoreversion; Check: NeedsStaticUpdate
Source: "Kars\Kars-vst.dll"; DestDir: "{app}\VST2"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "{#bin}\VST3\mda-vst3.vst3\*"; DestDir: "{app}\VST3\KingKStudio Extras\mda-vst3.vst3"; Flags: recursesubdirs ignoreversion
Source: "README.md"; DestDir: "{app}"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "INSTALL.md"; DestDir: "{app}"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "CHANGELOG.md"; DestDir: "{app}"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "LIMITATIONS.md"; DestDir: "{app}"; Flags: ignoreversion; Check: NeedsStaticUpdate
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
Source: "DAW\notices\*"; DestDir: "{app}\Notices\DAW"; Flags: recursesubdirs ignoreversion; Check: NeedsStaticUpdate
Source: "KKD\notices\*"; DestDir: "{app}\Notices\Drums"; Flags: recursesubdirs ignoreversion; Check: NeedsStaticUpdate
Source: "KKG\licenses\*"; DestDir: "{app}\Notices\Guitar"; Flags: recursesubdirs ignoreversion; Check: NeedsStaticUpdate
Source: "Kars\notices\*"; DestDir: "{app}\Notices\Kars"; Flags: recursesubdirs ignoreversion; Check: NeedsStaticUpdate
Source: "Space\..\Notices\Media.md"; DestDir: "{app}\Notices"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "{#bin}\VST3\Crown Compressor.vst3\*"; DestDir: "{app}\VST3\Crown Compressor.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\Crown Reverb.vst3\*"; DestDir: "{app}\VST3\Crown Reverb.vst3"; Flags: recursesubdirs ignoreversion
Source: "{#bin}\VST3\Crown Delay.vst3\*"; DestDir: "{app}\VST3\Crown Delay.vst3"; Flags: recursesubdirs ignoreversion
#ifdef MaintenancePatch
Source: "RELEASE-3.0.12.md"; DestDir: "{app}"; Flags: ignoreversion; Check: NeedsStaticUpdate
#else
Source: "RELEASE-3.0.12.md"; DestDir: "{app}"; Flags: ignoreversion; Check: NeedsStaticUpdate
#endif
Source: "RELEASE-3.0.md"; DestDir: "{app}"; Flags: ignoreversion; Check: NeedsStaticUpdate
Source: "docs\kingkstudio3\*"; DestDir: "{app}\docs\kingkstudio3"; Excludes: "\gallery\*,\releases\*"; Flags: recursesubdirs ignoreversion; Check: NeedsStaticUpdate
#endif
[Icons]
Name: "{userdesktop}\KingKStudio 3"; Filename: "{app}\KingKStudio DAW\KingKStudio DAW.exe"; WorkingDir: "{app}"; Tasks: desktop; Check: not IsProbe
Name: "{group}\KingKStudio 3"; Filename: "{app}\KingKStudio DAW\KingKStudio DAW.exe"; WorkingDir: "{app}"; Check: not IsProbe
[Code]
var
  DrumLibraries: TInputOptionWizardPage;
  ExpansionIds: array[0..6] of String;
procedure InitializeWizard;
begin
  ExpansionIds[0] := 'crocell'; ExpansionIds[1] := 'jester-ir';
  ExpansionIds[2] := 'avl-drums'; ExpansionIds[3] := 'freepats-bass';
  ExpansionIds[4] := 'freepats-guitar'; ExpansionIds[5] := 'midi-chords';
  ExpansionIds[6] := 'midi-progressions';
  DrumLibraries := CreateInputOptionPage(wpSelectTasks, 'Optional expansions',
    'Choose free studio libraries',
    'All downloads are optional. You can install or resume them later in Expand Your Studio.',
    False, False);
  DrumLibraries.Add('CrocellKit 1.1 - 5.65 GB download, 9.02 GB installed');
  DrumLibraries.Add('Jester Dyne Brutal IR 1.0 - 3.92 MB download');
  DrumLibraries.Add('AVL Drumkits 1.0 - 29.35 MB download');
  DrumLibraries.Add('FreePats Picked Bass SF2 - 2.35 MB download');
  DrumLibraries.Add('FreePats Clean Guitar SF2 - 6.60 MB download');
  DrumLibraries.Add('Free MIDI Chords - 6.27 MB download');
  DrumLibraries.Add('Free MIDI Progressions - 4.63 MB download');
end;
procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID = DrumLibraries.ID) and
     FileExists(ExpandConstant('{app}\PrivateRC1Bank\CrocellKit\index.json')) then begin
    DrumLibraries.Values[0] := False;
    DrumLibraries.CheckListBox.ItemEnabled[0] := False;
    DrumLibraries.CheckListBox.Items[0] := 'CrocellKit 1.1 - already installed';
  end;
end;
procedure CurStepChanged(CurStep: TSetupStep);
var ResultCode, I: Integer; Selected: String;
begin
  if (CurStep = ssPostInstall) and not WizardSilent then begin
    Selected := '';
    for I := 0 to 6 do if DrumLibraries.Values[I] then begin
      if Selected <> '' then Selected := Selected + ',';
      Selected := Selected + ExpansionIds[I];
    end;
    if Selected <> '' then
      if not Exec(ExpandConstant('{app}\CrownUpdates.exe'), '--expansions-auto ' + Selected,
          '', SW_SHOWNORMAL, ewNoWait, ResultCode) then
        MsgBox('Core installation succeeded. Retry optional downloads from Expand Your Studio.', mbInformation, MB_OK);
  end;
end;
#include "ReleaseFileHashes.iss"
function IsProbe: Boolean;
begin
  Result := ExpandConstant('{param:KKSQA|0}')='1';
end;
function IsOnline: Boolean;
begin
  Result := ExpandConstant('{param:KKSOnline|0}')='1';
end;
function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := '';
#ifdef WorkflowPatch
  if not FileExists(ExpandConstant('{app}\KingKStudio DAW\KingKStudio DAW.exe')) then Result:='An existing KingKStudio installation is required.';
#endif
  if CompareText(ExtractFileName(ExpandConstant('{app}')),'Suite2')<>0 then Result:='Choose a separate Suite2 folder.';
  if IsProbe and DirExists(ExpandConstant('{app}')) and not FileExists(ExpandConstant('{app}\Crown.channel')) then Result:='Test destination must be new or an identified installation.';
end;

[Run]
Filename: "{app}\KingKStudio DAW\KingKStudio DAW.exe"; Description: "Run KingKStudio"; Flags: nowait postinstall skipifsilent; Check: not IsProbe and not IsOnline
