param(
 [Parameter(Mandatory=$true)][string]$Candidate,
 [string]$Baseline,
 [double]$MaximumRegressionPercent=5
)
$ErrorActionPreference='Stop'
function Read-ProjectReport([string]$Path) {
 $s=Get-Content -LiteralPath $Path -Raw
 if($s -notmatch 'Device Focusrite USB ASIO / 44100 / 192'){throw 'Required ASIO configuration was not measured'}
 if($s -notmatch 'duration_s=([\d.]+)'){throw 'Missing project duration'}
 $duration=[double]::Parse($Matches[1],[Globalization.CultureInfo]::InvariantCulture)
 $result=@{}
 foreach($phase in 'FULL','INTERACTION'){
   $pattern='(?m)^'+$phase+' callbacks=(\d+) avg_util_pct=([\d.]+) max_ms=([\d.]+) deadline_misses=(\d+) long_gaps=(\d+)'
   if($s -notmatch $pattern){throw "Missing $phase callback report"}
   $m=$Matches.Clone()
   $rec=@{Callbacks=[long]$m[1];Util=[double]$m[2];Max=[double]$m[3];Misses=[long]$m[4];Gaps=[long]$m[5]}
   $tail=$s.Substring($s.IndexOf($m[0],[StringComparison]::Ordinal))
   if($tail -notmatch 'avg_ms=([\d.]+) p95_ms=([\d.]+) p99_ms=([\d.]+)'){throw "Missing $phase percentiles"}
   $rec.Avg=[double]$Matches[1];$rec.P95=[double]$Matches[2];$rec.P99=[double]$Matches[3]
   if($tail -notmatch 'driver_xrun_delta=(-?\d+) aggregate_delta=(-?\d+)'){throw "Missing $phase underrun counters"}
   $rec.Driver=[long]$Matches[1];$rec.Aggregate=[long]$Matches[2]
   $result[$phase]=$rec
 }
 if($result.FULL.Callbacks -lt .98*$duration*44100/192){throw 'Full project playback incomplete'}
 if($result.INTERACTION.Callbacks -lt 35*44100/192){throw 'Interaction playback incomplete'}
 return $result
}
$c=Read-ProjectReport $Candidate
$b=if($Baseline){Read-ProjectReport $Baseline}else{$null}
$budget=1000.*192/44100
$fail=@()
foreach($phase in 'FULL','INTERACTION'){
 $v=$c[$phase]
 Write-Output "$phase avg_ms=$($v.Avg) p95_ms=$($v.P95) p99_ms=$($v.P99) max_ms=$($v.Max) misses=$($v.Misses) gaps=$($v.Gaps) driver_xruns=$($v.Driver)"
 if($v.Misses -gt 0 -or $v.Gaps -gt 0 -or $v.Aggregate -gt 0 -or $v.Driver -gt 0 -or $v.Max -gt $budget){$fail+="$phase exceeded the real-time budget or reported an underrun"}
 if($b){foreach($metric in 'Avg','P95','P99'){
   if($v[$metric] -gt $b[$phase][$metric]*(1+$MaximumRegressionPercent/100)){$fail+="$phase $metric regressed"}
 }}
}
if($fail.Count){throw ($fail -join [Environment]::NewLine)}
Write-Output 'Real-project callback checks passed. Driver xrun -1 means unavailable.'