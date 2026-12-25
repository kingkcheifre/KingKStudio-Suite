param(
 [Parameter(Mandatory=$true)][string]$Baseline,
 [Parameter(Mandatory=$true)][string]$Candidate,
 [Parameter(Mandatory=$true)][string]$Stage,
 [Parameter(Mandatory=$true)][string]$Output,
 [Parameter(Mandatory=$true)][string]$InnoCompiler,
 [Parameter(Mandatory=$true)][string]$ProjectRealtimeReport,
 [string]$ProjectRealtimeBaseline
)
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
if(!(Test-Path -LiteralPath $Stage -PathType Container)){throw 'Missing release stage'}
if(!(Test-Path -LiteralPath $InnoCompiler -PathType Leaf)){throw 'Missing Inno compiler'}
& "$PSScriptRoot\Check-RealtimeRelease.ps1" -Baseline $Baseline -Candidate $Candidate
& "$PSScriptRoot\Check-ProjectRealtime.ps1" -Candidate $ProjectRealtimeReport -Baseline $ProjectRealtimeBaseline
$channel=(Get-Content -LiteralPath "$repo\Updates\Crown.channel" -Raw).Trim()
if($channel -notmatch '^KingKStudio\.Crown\|(\d+\.\d+\.\d+)$'){throw 'Invalid release version'}
$version=$Matches[1]
$previous=$env:KKS_STAGE
try {
 $env:KKS_STAGE=(Resolve-Path -LiteralPath $Stage).Path
 & $InnoCompiler /DReleaseStage "/O$Output" "/FKingKStudio-$version-Core-Setup" "$repo\Suite.iss"
 if($LASTEXITCODE -ne 0){throw 'Core compilation failed'}
} finally {$env:KKS_STAGE=$previous}
