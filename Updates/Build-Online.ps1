param(
 [Parameter(Mandatory=$true)][string]$Manifest,
 [Parameter(Mandatory=$true)][string]$OutputDirectory,
 [Parameter(Mandatory=$true)][string]$Icon,
 [switch]$LocalTest
)
$ErrorActionPreference='Stop'
$src=(Resolve-Path -LiteralPath $PSScriptRoot).Path
$manifestPath=(Resolve-Path -LiteralPath $Manifest).Path
$iconPath=(Resolve-Path -LiteralPath $Icon).Path
$config=Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
$v=[Version]::Parse($config.version)
if($v.Build -lt 0 -or $v.Revision -ne -1 -or $config.files.Count -lt 1 -or $config.files.Count -gt 100){throw 'Invalid release manifest'}
if($config.baseUrl -ne "https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v$v" -and $config.baseUrl -ne "https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v$v-components"){throw 'Unexpected release URL'}
for($i=0;$i -lt $config.files.Count;$i++){
 $expected=if($v -ge [Version]"3.0.11"){if($i -eq 0){"KingKStudio-$v-Core-Setup.exe"}else{"KingKStudio-$v-Core-Setup-$i.bin"}}else{if($i -eq 0){"KingKStudio-$v-Windows-Setup.exe"}else{"KingKStudio-$v-Windows-Setup-$i.bin"}}
 $f=$config.files[$i]
 if($f.name -ne $expected -or $f.sha256 -notmatch '^[a-f0-9]{64}$' -or $f.size -le 0 -or $f.size -ge 2147483648){throw 'Invalid package file'}
}
foreach($component in $config.components){
 if($component.id -notmatch '^[a-z0-9-]+$' -or $component.version -notmatch '^\d+\.\d+\.\d+$' -or
    $component.baseUrl -notmatch '^https://github\.com/kingkcheifre/KingKStudio-Suite/releases/download/v\d+\.\d+\.\d+(-components)?$' -or
    $component.files.Count -lt 1 -or $component.assets.Count -lt 1 -or
    $component.installBytes -le 0 -or $component.tempBytes -lt 0){throw 'Invalid required component'}
 for($i=0;$i -lt $component.files.Count;$i++){
  $f=$component.files[$i]
  $suffix=if($i -eq 0){'.exe'}else{"-$i.bin"}
  $expected="KingKStudio-Factory-Muldjord-$($component.version)-Setup$suffix"
  if($f.name -ne $expected -or $f.sha256 -notmatch '^[a-f0-9]{64}$' -or $f.size -le 0 -or $f.size -ge 2147483648){throw 'Invalid component payload'}
 }
 foreach($a in $component.assets){
  if($a.path -notmatch '^(MuldjordKit3|MuldjordProduction)/' -or $a.path.Contains('..') -or $a.sha256 -notmatch '^[a-f0-9]{64}$' -or $a.size -lt 0){throw 'Invalid factory asset'}
 }
}
New-Item -ItemType Directory -Force $OutputDirectory | Out-Null
$out=(Resolve-Path -LiteralPath $OutputDirectory).Path
$csc="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
$helper=Join-Path $out 'CrownUpdates.exe'
& $csc /nologo /target:winexe /optimize+ "/win32icon:$iconPath" "/out:$helper" /r:System.IO.Compression.dll,System.IO.Compression.FileSystem.dll,System.Drawing.dll,System.Windows.Forms.dll,System.Web.Extensions.dll (Join-Path $src 'CrownUpdates.cs') (Join-Path $src 'OnlineUpdate.cs') (Join-Path $src 'VerifiedTransfer.cs') (Join-Path $src 'CrocellExpansion.cs') (Join-Path $src 'ExpansionCatalog.cs') (Join-Path $src 'Discovery.cs')
if($LASTEXITCODE){throw 'Updater compile failed'}
$versionSource=Join-Path $out 'OnlineVersion.cs'
$versionText="using System.Reflection;`r`n[assembly: AssemblyTitle(`"KingKStudio Online Setup`")]`r`n[assembly: AssemblyProduct(`"KingKStudio`")]`r`n[assembly: AssemblyVersion(`"$v.0`")]`r`n[assembly: AssemblyFileVersion(`"$v.0`")]`r`n"
[IO.File]::WriteAllText($versionSource,$versionText,[Text.UTF8Encoding]::new($false))
$setup=Join-Path $out "KingKStudio-v$v-Online-Setup.exe"
$options=@('/target:winexe')
if($LocalTest){$options=@('/target:exe','/define:LOCAL_TEST')}
$setupSource=(Resolve-Path -LiteralPath (Join-Path $src 'OnlineSetup.cs')).Path
$arguments=@('/nologo')+$options+@('/optimize+',"/win32icon:$iconPath","/out:$setup","/resource:$manifestPath,KingKStudio.Online.Manifest.json","/resource:$helper,KingKStudio.Online.Updater.exe",'/r:System.Drawing.dll,System.Windows.Forms.dll,System.Web.Extensions.dll',$setupSource,(Join-Path $src 'VerifiedTransfer.cs'),$versionSource)
& $csc @arguments
if($LASTEXITCODE){throw 'Online setup compile failed'}
"Built $setup"
