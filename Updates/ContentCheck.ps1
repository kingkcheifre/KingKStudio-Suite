param([string]$Bank)
$ErrorActionPreference='Stop'
& "$PSScriptRoot/Check.ps1" -Test
$base=(Get-ChildItem "$PSScriptRoot/../QA/Update-*" -Directory|Sort-Object LastWriteTime -Descending|Select-Object -First 1).FullName
$app="$base/CrownUpdates.exe"
$profile="$base/Profile"
$downloads="$base/Downloads"
New-Item -ItemType Directory "$downloads/Snare","$base/IRs" -Force|Out-Null
$wave="$base/IRs/Cab 48k.wav"
$writer=[IO.BinaryWriter]::new([IO.File]::Create($wave))
try{
 $writer.Write([Text.Encoding]::ASCII.GetBytes("RIFF"));$writer.Write(196)
 $writer.Write([Text.Encoding]::ASCII.GetBytes("WAVEfmt "));$writer.Write(16)
 $writer.Write([int16]1);$writer.Write([int16]1);$writer.Write(48000);$writer.Write(96000);$writer.Write([int16]2);$writer.Write([int16]16)
 $writer.Write([Text.Encoding]::ASCII.GetBytes("data"));$writer.Write(160);$writer.Write([int16]26000);$writer.Write([byte[]]::new(158))
}finally{$writer.Dispose()}
[IO.Compression.ZipFile]::CreateFromDirectory("$base/IRs","$downloads/IRs.zip")
Copy-Item $wave "$downloads/Snare/Snare Hard.wav"
Copy-Item $Bank "$downloads/Example.sf2"
'{"architecture":"Linear","version":"0.5.4","config":{"receptive_field":1,"bias":false},"weights":[1]}'|Set-Content "$downloads/Test.nam" -Encoding ascii
Copy-Item "$downloads/Test.nam" "$downloads/Duplicate.nam"
'{}'|Set-Content "$downloads/Invalid.nam"
Get-ChildItem $downloads -File -Recurse|ForEach-Object {$_.LastWriteTimeUtc=[datetime]::UtcNow.AddMinutes(-1)}
function Invoke-Discovery {
 & $app --discover $profile $downloads
 if($LASTEXITCODE){throw "Discovery failed"}
}
Invoke-Discovery
$index="$profile/Content/Index.txt"
$hash=(Get-FileHash $index).Hash
Invoke-Discovery
if($hash -ne (Get-FileHash $index).Hash){throw 'Incremental scan'}
if(@(Get-ChildItem "$profile/Content/Captures/*.nam").Count -ne 1){throw 'NAM count'}
foreach($f in 'KingKGuitar/Cabinet Library/Cab @48000.wav','Content/Drums/Snare/Snare Hard.wav','Content/SoundFonts/Example.sf2'){
 if(!(Test-Path "$profile/$f")){throw "Missing $f"}
}
if(!(Select-String 'Incompatible.*Invalid.nam' "$profile/Content/Library.txt")){throw 'invalid NAM'}
Write-Output 'PASS discovery, ZIP, drums, NAM deduplication, rejection, SF2, incremental index'
$v=(Get-Content "$PSScriptRoot/Crown.channel").Split('|')[1]
foreach($case in @(@($v,$false),@('9.0.0',$true),@('9.0.0',$false))){
 $version=$case[0]
 $asset="KingKStudio-Suite-V$version.exe"
 $url="https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v$version/$asset"
 @{draft=$false;prerelease=$case[1];tag_name="v$version";assets=@(@{name=$asset;browser_download_url=$url;state='uploaded'})}|ConvertTo-Json -Depth 5|Set-Content "$base/stable.json" -Encoding ascii
 $result=& $app --fixture "$base/stable.json"
 if($case[1] -or $version -eq $v){if($result -ne "Current $v"){throw 'wrong current version'}}elseif($result -ne $url){throw 'wrong upgrade'}
 Write-Output "PASS v$version prerelease=$($case[1]) $result"
}
& $app --online
if($LASTEXITCODE){throw 'online check failed'}
