#ifndef bin
#define bin "..\pubbin"
#endif
#ifndef DawFile
#define DawFile "..\pubbin\Standalone\KingKStudio DAW.exe"
#endif
#define PatchHash GetSHA256OfFile(DawFile)
#ifndef HelperFile
#define HelperFile "..\pubbin\CrownUpdates.exe"
#endif
#include "Version.iss"
#define BaseVersion "2.0.0"
[Setup]
VersionInfoVersion={#SuiteVersion}.0
AppName=KingKStudio Suite 2 Patch
AppVersion={#SuiteVersion}
AppPublisher=KingKStudio
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
CreateAppDir=no
Uninstallable=no
DisableWelcomePage=no
DisableReadyPage=no
CloseApplications=no
RestartApplications=no
SetupIconFile=branding\KKS.ico
OutputDir=..\publish
OutputBaseFilename=KingKStudio-Suite-V{#SuiteVersion}-Patch
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
[Files]
Source: "{#DawFile}"; DestName: "KingKStudio DAW.exe"; Flags: dontcopy
Source: "{#HelperFile}"; Flags: dontcopy
Source: "Updates\Crown.channel"; Flags: dontcopy
Source: "{#bin}\Standalone\KingKGuitar.exe"; Flags: dontcopy
Source: "{#bin}\Standalone\KingKDrums.exe"; Flags: dontcopy
Source: "{#bin}\VST3\KingKGuitar.vst3\Contents\x86_64-win\KingKGuitar.vst3"; Flags: dontcopy
Source: "{#bin}\VST3\KingKDrums.vst3\Contents\x86_64-win\KingKDrums.vst3"; Flags: dontcopy
[Code]
const
  Original = '70B046AD6291527F4507E50BF0E8AE5FEEAB73DA33DFAC06C207C860CA66584F';
  UpdateHash = '{#PatchHash}';
var
  Root, Target, Backup: String;
  Restore: Boolean;
  Choice: TInputOptionWizardPage;

function MoveFileEx(OldPath, NewPath: String; Flags: LongWord): Boolean;
external 'MoveFileExW@kernel32.dll stdcall';
function Attributes(Path: String): LongWord;
external 'GetFileAttributesW@kernel32.dll stdcall';

function Matches(Path, Digest: String): Boolean;
begin
  Result := FileExists(Path) and (CompareText(GetSHA256OfFile(Path), Digest) = 0);
end;

procedure InitializeWizard;
var i: Integer;
begin
  Root := RemoveBackslash(ExpandConstant('{param:SUITE|{localappdata}\KingKStudio\Suite2}'));
  Target := Root + '\KingKStudio DAW\KingKStudio DAW.exe';
  Backup := Root + '\Rollback-{#BaseVersion}\KingKStudio DAW.exe';

  Restore := False;
  for i := 1 to ParamCount do if Uppercase(ParamStr(i)) = '/ROLLBACK' then Restore := True;
  WizardForm.WelcomeLabel2.Caption := 'Save your project and close KingKStudio DAW before continuing.' + #13#10#13#10 +
    'This patch updates the DAW, updater and bundled guitar and drum libraries. It keeps a verified copy of v{#BaseVersion} for rollback.' + #13#10#13#10 + Root;
  Choice := CreateInputOptionPage(wpWelcome,'The Crown Update','Select a DAW version',
    'Run this patch again to restore v{#BaseVersion}. Factory content and user settings stay in place.',True,False);
  Choice.Add('Install v{#SuiteVersion}  /  Mixer, Layers, discovery and updates');
  Choice.Add('Restore the original v{#BaseVersion} DAW');
  if Restore then Choice.SelectedValueIndex := 1 else Choice.SelectedValueIndex := 0;
end;

function Busy(Path: String): Boolean;
var Stream: TFileStream;
begin
  Result := True;
  try
    Stream := TFileStream.Create(Path, fmOpenReadWrite or fmShareExclusive);
    Stream.Free;
    Result := False;
  except
  end;
end;

const
  Key = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\KingKStudio.Suite.Crown.2_is1';
  BatchA = '98E6F17C6CFBD89E8495A4AEBF5B7DADBD30BD2B9CF0C5C2B67A870CDA1DBA0D';
function PrepareToInstall(var NeedsRestart:Boolean):String;
var
  i,Done:Integer;
  Names,Files,OldHash,NewHash,Previous,Saved,Temp:array[0..6] of String;
  Registered,NameChanged:Boolean;
  OldName,OldVersion,Location,Version,Payload,Dir:String;
begin
  Restore:=Choice.SelectedValueIndex=1;
  Dir:=ExtractFileDir(Backup);
  Result:='Expected a public Suite2 installation.';
  if (CompareText(ExtractFileName(Root),'Suite2')<>0) or not FileExists(Target) then exit;
  if ((Attributes(Root) or Attributes(ExtractFileDir(Target))) and $400)<>0 then exit;
  Registered:=CompareText(Root,ExpandConstant('{localappdata}\KingKStudio\Suite2'))=0;
  if Registered then begin
    Result:='Cannot verify the current Windows installation. Open this patch as your normal Windows user.';
    if not RegQueryStringValue(HKCU64,Key,'DisplayName',OldName) or
       not RegQueryStringValue(HKCU64,Key,'DisplayVersion',OldVersion) or
       not RegQueryStringValue(HKCU64,Key,'InstallLocation',Location) then exit;
    if (CompareText(RemoveBackslash(Location),Root)<>0) or
       ((OldVersion<>'{#BaseVersion}') and (OldVersion<>'{#SuiteVersion}')) then exit;
  end;
  Names[0]:='KingKStudio DAW.exe'; Names[1]:='CrownUpdates.exe'; Names[2]:='Crown.channel';
  Files[0]:=Target; Files[1]:=Root+'\'+Names[1]; Files[2]:=Root+'\'+Names[2];
  Names[3]:='KingKGuitar.exe'; Names[4]:='KingKDrums.exe';
  Names[5]:='KingKGuitar.vst3'; Names[6]:='KingKDrums.vst3';
  Files[3]:=Root+'\KingKGuitar\'+Names[3]; Files[4]:=Root+'\KingKDrums\'+Names[4];
  for i:=5 to 6 do Files[i]:=Root+'\VST3\'+Names[i]+'\Contents\x86_64-win\'+Names[i];
  OldHash[3]:='D19087FA406BDBE9B532065B5847A7BD34CF1612319E5B3A664D1D74C778F045';
  OldHash[4]:='A5DA714EFC1CE3E3D6E25A27508ECFFBA8158DC2A812607E2E2BC112564FE2E3';
  OldHash[5]:='C0BB947288C1664ACBECFE22A85AC87EF4BB2C98BF9751978C44B5771EC05D6A';
  OldHash[6]:='8C67CD4278BF33C9B3179C114227A2E7EED17958D244F6CB176EE18E65DA6261';
  NewHash[3]:='{#GetSHA256OfFile(bin + "\Standalone\KingKGuitar.exe")}';
  NewHash[4]:='{#GetSHA256OfFile(bin + "\Standalone\KingKDrums.exe")}';
  NewHash[5]:='{#GetSHA256OfFile(bin + "\VST3\KingKGuitar.vst3\Contents\x86_64-win\KingKGuitar.vst3")}';
  NewHash[6]:='{#GetSHA256OfFile(bin + "\VST3\KingKDrums.vst3\Contents\x86_64-win\KingKDrums.vst3")}';
  OldHash[0]:=Original;
  OldHash[1]:='7B1646BE09AE6208B0F185BBC836169F44F0CAD8D51F69B20153FD174DCBAB93';
  OldHash[2]:='779A41E31229DC508CB565E0011BE59F836D42586E715A0ACE5F059E64F2B30F';
  NewHash[0]:=UpdateHash;
  NewHash[1]:='{#GetSHA256OfFile(HelperFile)}';
  NewHash[2]:='{#GetSHA256OfFile("Updates\Crown.channel")}';
  if Restore then Version:='{#BaseVersion}' else Version:='{#SuiteVersion}';
  Result:='Check the rollback directory before continuing.';
  if not ForceDirectories(Dir) or ((Attributes(Dir) and $400)<>0) then exit;
  for i:=0 to 6 do begin
    Saved[i]:=Dir+'\'+Names[i];
    Previous[i]:=Files[i]+'.{#SuiteVersion}-prev'; Temp[i]:=Files[i]+'.{#SuiteVersion}-stage';
    Result:='Unexpected or modified file: '+Names[i]+'. No installed files replaced.';
    if ((Attributes(Files[i]) and $400)<>0) or FileExists(Previous[i]) or FileExists(Temp[i]) then exit;
    if not Matches(Files[i],OldHash[i]) and not Matches(Files[i],NewHash[i]) and
       not ((i=0) and (Matches(Target,BatchA) or Matches(Target,'D22CA3FE5C38D5B631CD4884C3667817B6EC5A9CF22F0F04757600D5750D3513') or Matches(Target,'3BCAFB3B608121AF37B874438D3097F50166D1ADBC46B9B0C01A2A47BB54E408'))) and
       not ((i=1) and (Matches(Files[i],'DE4E1D5C33305390E4ED209D6AA6325CE26F1FF00DA62B8D82D0AFFE2EC0A907') or Matches(Files[i],'399EE318257E9DD0EBD3A2CAFEB8AEF6D182607663119E57FC1B60A06F7D2654'))) then exit;
    Result:='Close KingKStudio DAW and its update helper, then retry.';
    if Busy(Files[i]) then exit;
    Result:='Could not verify the original v{#BaseVersion} backup of '+Names[i];
    if not FileExists(Saved[i]) then begin
      if not Matches(Files[i],OldHash[i]) then exit;
      if not FileCopy(Files[i],Saved[i],True) then exit;
    end;
    if ((Attributes(Saved[i]) and $400)<>0) or not Matches(Saved[i],OldHash[i]) then exit;
  end;
  Done:=0; NameChanged:=False;
  Result:='Could not prepare verified replacement files.';
  try
    for i:=0 to 6 do begin
      if Restore then begin
        Payload:=Saved[i]; NewHash[i]:=OldHash[i];
      end else begin
        ExtractTemporaryFile(Names[i]);
        Payload:=ExpandConstant('{tmp}\')+Names[i];
      end;
      if not FileCopy(Payload,Temp[i],True) or not Matches(Temp[i],NewHash[i]) then exit;
    end;
    Result:='Could not replace the installed files. Close KingKStudio DAW and retry.';
    for i:=0 to 6 do begin
      if Busy(Files[i]) or not FileCopy(Files[i],Previous[i],True) then exit;
      if not MoveFileEx(Temp[i],Files[i],9) then begin DeleteFile(Previous[i]);exit;end;
      Done:=i+1;
      if not Matches(Files[i],NewHash[i]) then exit;
    end;
    if Registered then begin
      Result:='Windows could not update the installed version. Setup will restore the previous files.';
      if not RegWriteStringValue(HKCU64,Key,'DisplayName','KingKStudio Suite v'+Version+' — The Crown Update') then exit;
      NameChanged:=True;
      if not RegWriteStringValue(HKCU64,Key,'DisplayVersion',Version) then exit;
    end;
    Result:='';
  finally
    if (Result<>'') and NameChanged then RegWriteStringValue(HKCU64,Key,'DisplayName',OldName);
    for i:=0 to 6 do begin
      if FileExists(Temp[i]) then DeleteFile(Temp[i]);
      if i<Done then begin
        if Result='' then DeleteFile(Previous[i])
        else if not MoveFileEx(Previous[i],Files[i],9) then Result:='Recovery required. Previous file: '+Previous[i];
      end;
    end;
  end;
end;
