param(
 [Parameter(Mandatory=$true)][Version]$Version,
 [Parameter(Mandatory=$true)][string]$InstallerDirectory,
 [Parameter(Mandatory=$true)][string]$Output,
 [long]$FreshBytes=30000000000,
 [long]$UpgradeBytes=12000000000
)
$ErrorActionPreference='Stop'
if($Version.Build -lt 0 -or $Version.Revision -ne -1){throw 'Use a three-part stable version'}
$names=@("KingKStudio-$Version-Windows-Setup.exe")
$volumes=@(Get-ChildItem -LiteralPath $InstallerDirectory -File -Filter "KingKStudio-$Version-Windows-Setup-*.bin")
if(!$volumes.Count){throw 'No installer data volumes found'}
for($i=1;$i -le $volumes.Count;$i++){$names += "KingKStudio-$Version-Windows-Setup-$i.bin"}
$files=foreach($name in $names){
 $f=Get-Item -LiteralPath (Join-Path $InstallerDirectory $name)
 if($f.Length -le 0 -or $f.Length -ge 2147483648){throw "Invalid GitHub asset size: $name"}
 @{name=$name;size=$f.Length;sha256=(Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash.ToLowerInvariant()}
}
$manifest=@{version=$Version.ToString();baseUrl="https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v$Version";freshBytes=$FreshBytes;upgradeBytes=$UpgradeBytes;files=@($files)}
[IO.File]::WriteAllText([IO.Path]::GetFullPath($Output),($manifest | ConvertTo-Json -Depth 5),[Text.UTF8Encoding]::new($false))
