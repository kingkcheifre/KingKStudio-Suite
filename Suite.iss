#ifdef Personal
#define Edition "Personal"
#else
#define Edition "Public"
#endif
[Setup]
AppId=KingKStudio.Suite.Beta
AppName=KingKStudio Suite
AppVersion=1.0.2-beta.1
AppVerName=KingKStudio Suite 1.0.2 {#Edition} Beta
AppPublisher=KingKStudio
DefaultDirName={autopf}\KingKStudio\Suite
DisableDirPage=no
DefaultGroupName=KingKStudio Suite
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern
ShowLanguageDialog=yes
Compression=lzma2/fast
SolidCompression=no
OutputBaseFilename=KingKStudio-Suite-V1.0.2-{#Edition}-Beta
#ifdef Probe
OutputDir=..\publish\test
PrivilegesRequired=lowest
Uninstallable=yes
CreateUninstallRegKey=no
#define V "{app}\testVST3"
#define D "{app}\testData"
#else
OutputDir=..\publish
PrivilegesRequired=admin
#define V "{commoncf64}\VST3"
#define D "{commonappdata}"
#endif
[Languages]
Name: en; MessagesFile: "compiler:Default.isl"
Name: es; MessagesFile: "compiler:Languages\Spanish.isl"
[CustomMessages]
en.full=Complete suite
es.full=Suite completa
en.custom=Choose components
es.custom=Elegir componentes
en.desktop=Desktop shortcut
es.desktop=Acceso directo en el escritorio
en.solo=Standalone
es.solo=Independiente
en.sound=Factory instruments (DAW)
es.sound=Instrumentos incluidos (DAW)
en.samples=Factory sample library (DAW)
es.samples=Biblioteca de muestras (DAW)
en.docs=English and Spanish guides
es.docs=Guías en inglés y español
en.warn=Existing files detected. Close all audio applications and back up projects. Existing shared files are kept on uninstall. Check custom VST3 folders for duplicates. Keep prior uninstallers until you have tested the upgrade.
es.warn=Se detectaron archivos existentes. Cierre las aplicaciones de audio y haga copias de los proyectos. Al desinstalar se conservan los archivos compartidos anteriores. Revise las carpetas VST3 personalizadas para evitar duplicados. Conserve los desinstaladores anteriores hasta probar la actualización.
[Types]
Name: full; Description: "{cm:full}"
Name: custom; Description: "{cm:custom}"; Flags: iscustom
[Components]
Name: daw; Description: "KingKStudio DAW"; Types: full
Name: vox; Description: "KingKVox {cm:solo}"; Types: full
Name: voxv; Description: "KingKVox VST3"; Types: full
Name: guitar; Description: "KingKGuitar {cm:solo}"; Types: full
Name: guitarv; Description: "KingKGuitar VST3"; Types: full
Name: drums; Description: "KingKDrums {cm:solo}"; Types: full
Name: drumsv; Description: "KingKDrums VST3"; Types: full
Name: sound; Description: "{cm:sound}"; Types: full
Name: samples; Description: "{cm:samples}"; Types: full
Name: docs; Description: "{cm:docs}"; Types: full
Name: extras; Description: "mda JX10 + mda Limiter (VST3 x64, VC++ 2015-2022)"; Types: full
[Tasks]
Name: deskdaw; Description: "{cm:desktop} - KingKStudio DAW"; Components: daw; Flags: unchecked
Name: deskvox; Description: "{cm:desktop} - KingKVox"; Components: vox; Flags: unchecked
Name: deskguitar; Description: "{cm:desktop} - KingKGuitar"; Components: guitar; Flags: unchecked
Name: deskdrums; Description: "{cm:desktop} - KingKDrums"; Components: drums; Flags: unchecked
[Files]
Source: "MDA-LICENSE.txt"; DestDir: "{app}\Notices"; Flags: ignoreversion
Source: "DAW\SampleManifest.json"; DestDir: "{app}\Notices"; Flags: ignoreversion
Source: "..\pubbin\VST3\mda-vst3.vst3\*"; DestDir: "{#V}\KingKStudio Extras\mda-vst3.vst3"; Components: extras; Flags: onlyifdoesntexist recursesubdirs; Check: IncludeMDA
Source: "COPYRIGHT.md"; DestDir: "{app}\Notices"; Flags: ignoreversion
Source: "TRADEMARKS.md"; DestDir: "{app}\Notices"; Flags: ignoreversion

Source: "..\pubbin\Standalone\KingKStudio DAW.exe"; DestDir: "{app}\KingKStudio DAW"; Flags: ignoreversion; Components: daw
Source: "..\pubbin\Standalone\KingKVox.exe"; DestDir: "{app}\KingKVox"; Flags: ignoreversion; Components: vox
Source: "..\pubbin\VST3\KingKVox.vst3\Contents\Resources\moduleinfo.json"; DestDir: "{#V}\KingKVox.vst3\Contents\Resources"; Flags: ignoreversion uninsneveruninstall; Check: WasPresent('{#V}\KingKVox.vst3\Contents\Resources\moduleinfo.json'); Components: voxv
Source: "..\pubbin\VST3\KingKVox.vst3\Contents\Resources\moduleinfo.json"; DestDir: "{#V}\KingKVox.vst3\Contents\Resources"; Flags: ignoreversion; Check: not WasPresent('{#V}\KingKVox.vst3\Contents\Resources\moduleinfo.json'); Components: voxv
Source: "..\pubbin\VST3\KingKVox.vst3\Contents\x86_64-win\KingKVox.vst3"; DestDir: "{#V}\KingKVox.vst3\Contents\x86_64-win"; Flags: ignoreversion uninsneveruninstall; Check: WasPresent('{#V}\KingKVox.vst3\Contents\x86_64-win\KingKVox.vst3'); Components: voxv
Source: "..\pubbin\VST3\KingKVox.vst3\Contents\x86_64-win\KingKVox.vst3"; DestDir: "{#V}\KingKVox.vst3\Contents\x86_64-win"; Flags: ignoreversion; Check: not WasPresent('{#V}\KingKVox.vst3\Contents\x86_64-win\KingKVox.vst3'); Components: voxv
Source: "..\pubbin\Standalone\KingKGuitar.exe"; DestDir: "{app}\KingKGuitar"; Flags: ignoreversion; Components: guitar
Source: "..\pubbin\VST3\KingKGuitar.vst3\Contents\Resources\moduleinfo.json"; DestDir: "{#V}\KingKGuitar.vst3\Contents\Resources"; Flags: ignoreversion uninsneveruninstall; Check: WasPresent('{#V}\KingKGuitar.vst3\Contents\Resources\moduleinfo.json'); Components: guitarv
Source: "..\pubbin\VST3\KingKGuitar.vst3\Contents\Resources\moduleinfo.json"; DestDir: "{#V}\KingKGuitar.vst3\Contents\Resources"; Flags: ignoreversion; Check: not WasPresent('{#V}\KingKGuitar.vst3\Contents\Resources\moduleinfo.json'); Components: guitarv
Source: "..\pubbin\VST3\KingKGuitar.vst3\Contents\x86_64-win\KingKGuitar.vst3"; DestDir: "{#V}\KingKGuitar.vst3\Contents\x86_64-win"; Flags: ignoreversion uninsneveruninstall; Check: WasPresent('{#V}\KingKGuitar.vst3\Contents\x86_64-win\KingKGuitar.vst3'); Components: guitarv
Source: "..\pubbin\VST3\KingKGuitar.vst3\Contents\x86_64-win\KingKGuitar.vst3"; DestDir: "{#V}\KingKGuitar.vst3\Contents\x86_64-win"; Flags: ignoreversion; Check: not WasPresent('{#V}\KingKGuitar.vst3\Contents\x86_64-win\KingKGuitar.vst3'); Components: guitarv
Source: "..\pubbin\Standalone\KingKDrums.exe"; DestDir: "{app}\KingKDrums"; Flags: ignoreversion; Components: drums
Source: "..\pubbin\VST3\KingKDrums.vst3\Contents\Resources\moduleinfo.json"; DestDir: "{#V}\KingKDrums.vst3\Contents\Resources"; Flags: ignoreversion uninsneveruninstall; Check: WasPresent('{#V}\KingKDrums.vst3\Contents\Resources\moduleinfo.json'); Components: drumsv
Source: "..\pubbin\VST3\KingKDrums.vst3\Contents\Resources\moduleinfo.json"; DestDir: "{#V}\KingKDrums.vst3\Contents\Resources"; Flags: ignoreversion; Check: not WasPresent('{#V}\KingKDrums.vst3\Contents\Resources\moduleinfo.json'); Components: drumsv
Source: "..\pubbin\VST3\KingKDrums.vst3\Contents\x86_64-win\KingKDrums.vst3"; DestDir: "{#V}\KingKDrums.vst3\Contents\x86_64-win"; Flags: ignoreversion uninsneveruninstall; Check: WasPresent('{#V}\KingKDrums.vst3\Contents\x86_64-win\KingKDrums.vst3'); Components: drumsv
Source: "..\pubbin\VST3\KingKDrums.vst3\Contents\x86_64-win\KingKDrums.vst3"; DestDir: "{#V}\KingKDrums.vst3\Contents\x86_64-win"; Flags: ignoreversion; Check: not WasPresent('{#V}\KingKDrums.vst3\Contents\x86_64-win\KingKDrums.vst3'); Components: drumsv
Source: "DAW\FluidR3_GM.sf2"; DestDir: "{app}\KingKStudio DAW"; Flags: ignoreversion; Components: sound
Source: "DAW\KKS Factory 01\*.wav"; DestDir: "{app}\KingKStudio DAW\KKS Factory 01"; Flags: onlyifdoesntexist recursesubdirs; Components: samples
Source: "KKD\bank\*.flac"; DestDir: "{#D}\KingKStudio\KingKDrums\Factory"; Flags: onlyifdoesntexist; Components: drums or drumsv
Source: "KKD\bank\manifest.json"; DestDir: "{#D}\KingKStudio\KingKDrums\Factory"; Flags: onlyifdoesntexist; Components: drums or drumsv
Source: "DAW\notices\*.txt"; DestDir: "{app}\Notices\DAW"; Flags: ignoreversion
Source: "KKD\notices\*.txt"; DestDir: "{app}\Notices\KKD"; Flags: ignoreversion
Source: "KKG\licenses\*.txt"; DestDir: "{app}\Notices\KKG"; Flags: ignoreversion
Source: "KKV\licenses\*.txt"; DestDir: "{app}\Notices\KKV"; Flags: ignoreversion
Source: "DAW\Sample-Licensing.txt"; DestDir: "{app}\Notices"; Flags: ignoreversion
Source: "docs\*.md"; DestDir: "{app}\docs"; Flags: ignoreversion; Components: docs
Source: "THIRD-PARTY-NOTICES.md"; DestDir: "{app}\Notices"; Flags: ignoreversion
Source: "LICENSE"; DestDir: "{app}\Notices"; Flags: ignoreversion
#ifndef Probe
[Icons]
Name: "{group}\KingKStudio DAW"; Filename: "{app}\KingKStudio DAW\KingKStudio DAW.exe"; Components: daw
Name: "{autodesktop}\KingKStudio DAW"; Filename: "{app}\KingKStudio DAW\KingKStudio DAW.exe"; Components: daw; Tasks: deskdaw
Name: "{group}\KingKVox"; Filename: "{app}\KingKVox\KingKVox.exe"; Components: vox
Name: "{autodesktop}\KingKVox"; Filename: "{app}\KingKVox\KingKVox.exe"; Components: vox; Tasks: deskvox
Name: "{group}\KingKGuitar"; Filename: "{app}\KingKGuitar\KingKGuitar.exe"; Components: guitar
Name: "{autodesktop}\KingKGuitar"; Filename: "{app}\KingKGuitar\KingKGuitar.exe"; Components: guitar; Tasks: deskguitar
Name: "{group}\KingKDrums"; Filename: "{app}\KingKDrums\KingKDrums.exe"; Components: drums
Name: "{autodesktop}\KingKDrums"; Filename: "{app}\KingKDrums\KingKDrums.exe"; Components: drums; Tasks: deskdrums
Name: "{group}\English"; Filename: "{app}\docs\EN.md"; Components: docs
Name: "{group}\Español"; Filename: "{app}\docs\ES.md"; Components: docs
#endif
[Code]
function IncludeMDA: Boolean;
begin
  Result := not DirExists(ExpandConstant('{#V}\mda-vst3.vst3'));
end;
var Existing: TStringList;
function WasPresent(Path: String): Boolean;
begin Result := Existing.IndexOf(ExpandConstant(Path)) >= 0; end;
procedure Remember(Path: String);
begin if FileExists(ExpandConstant(Path)) then Existing.Add(ExpandConstant(Path)); end;
procedure InitializeWizard;
begin
 Existing := TStringList.Create;
 Remember('{localappdata}\Programs\KingKStudio DAW\KingKStudio DAW.exe');
 Remember('{autopf}\KingKVox\KingKVox.exe');
 Remember('{autopf}\KingKStudio\KingKDrums\KingKDrums.exe');
 Remember('{autopf}\KingKStudio\KingKGuitar\KingKGuitar.exe');
end;
function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
 Result := '';
 Remember('{#V}\KingKVox.vst3\Contents\Resources\moduleinfo.json');
 Remember('{#V}\KingKVox.vst3\Contents\x86_64-win\KingKVox.vst3');
 Remember('{#V}\KingKGuitar.vst3\Contents\Resources\moduleinfo.json');
 Remember('{#V}\KingKGuitar.vst3\Contents\x86_64-win\KingKGuitar.vst3');
 Remember('{#V}\KingKDrums.vst3\Contents\Resources\moduleinfo.json');
 Remember('{#V}\KingKDrums.vst3\Contents\x86_64-win\KingKDrums.vst3');
 if Existing.Count>0 then SuppressibleMsgBox(CustomMessage('warn'),mbInformation,MB_OK,IDOK);
end;

