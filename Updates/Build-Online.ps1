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
if($v.Build -lt 0 -or $v.Revision -ne -1 -or $config.files.Count -lt 2 -or $config.files.Count -gt 100){throw 'Invalid release manifest'}
if($config.baseUrl -ne "https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v$v"){throw 'Unexpected release URL'}
for($i=0;$i -lt $config.files.Count;$i++){
 $expected=if($i -eq 0){"KingKStudio-$v-Windows-Setup.exe"}else{"KingKStudio-$v-Windows-Setup-$i.bin"}
 $f=$config.files[$i]
 if($f.name -ne $expected -or $f.sha256 -notmatch '^[a-f0-9]{64}$' -or $f.size -le 0 -or $f.size -ge 2147483648){throw 'Invalid package file'}
}
New-Item -ItemType Directory -Force $OutputDirectory | Out-Null
$out=(Resolve-Path -LiteralPath $OutputDirectory).Path
$csc="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
$helper=Join-Path $out 'CrownUpdates.exe'
& $csc /nologo /target:winexe /optimize+ "/win32icon:$iconPath" "/out:$helper" /r:System.IO.Compression.dll,System.IO.Compression.FileSystem.dll,System.Drawing.dll,System.Windows.Forms.dll,System.Web.Extensions.dll (Join-Path $src 'CrownUpdates.cs') (Join-Path $src 'OnlineUpdate.cs')
if($LASTEXITCODE){throw 'Updater compile failed'}
$versionSource=Join-Path $out 'OnlineVersion.cs'
$versionText="using System.Reflection;`r`n[assembly: AssemblyTitle(`"KingKStudio Online Setup`")]`r`n[assembly: AssemblyProduct(`"KingKStudio`")]`r`n[assembly: AssemblyVersion(`"$v.0`")]`r`n[assembly: AssemblyFileVersion(`"$v.0`")]`r`n"
[IO.File]::WriteAllText($versionSource,$versionText,[Text.UTF8Encoding]::new($false))
$setup=Join-Path $out "KingKStudio-v$v-Online-Setup.exe"
$options=@('/target:winexe')
if($LocalTest){$options=@('/target:exe','/define:LOCAL_TEST')}
$setupSource=(Resolve-Path -LiteralPath (Join-Path $src 'OnlineSetup.cs')).Path
$arguments=@('/nologo')+$options+@('/optimize+',"/win32icon:$iconPath","/out:$setup","/resource:$manifestPath,KingKStudio.Online.Manifest.json","/resource:$helper,KingKStudio.Online.Updater.exe",'/r:System.Drawing.dll,System.Windows.Forms.dll,System.Web.Extensions.dll',$setupSource,$versionSource)
& $csc @arguments
if($LASTEXITCODE){throw 'Online setup compile failed'}
"Built $setup"
