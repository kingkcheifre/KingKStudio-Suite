param(
 [Parameter(Mandatory=$true)][string]$Baseline,
 [Parameter(Mandatory=$true)][string]$Candidate,
 [double]$TolerancePct=10
)
$ErrorActionPreference='Stop'
function Read-Profile([string]$Path) {
 $lines=Get-Content -LiteralPath $Path
 if(!($lines -match '^Requested Focusrite USB ASIO: .*Focusrite USB ASIO / 44100 / 192')){throw "Unmatched ASIO configuration in $Path"}
 $rows=@{}
 foreach($line in $lines){
  if($line -match '^ASIO (stem-only|KKD-only|combined|dense|split) callbacks=(\d+) avg_util_pct=([\d.]+) max_ms=([\d.]+) deadline_misses=(\d+) long_gaps=(\d+) max_gap_ms=([\d.]+) peak=([\d.]+)'){
   $rows[$Matches[1]]=[pscustomobject]@{Callbacks=[int]$Matches[2];Util=[double]$Matches[3];MaxMs=[double]$Matches[4];Misses=[int]$Matches[5];Gaps=[int]$Matches[6];Peak=[double]$Matches[8]}
  }
 }
 foreach($name in 'stem-only','KKD-only','combined','dense','split'){if(!$rows.ContainsKey($name)){throw "Missing $name in $Path"}}
 return $rows
}
$a=Read-Profile $Baseline
$b=Read-Profile $Candidate
if(!(Get-Content -LiteralPath $Candidate | Where-Object {$_ -match 'Plain clip reference cases=\d+ max_sample_error=0(\.0+)?$'})){throw 'Clip equivalence not verified'}
foreach($name in 'stem-only','KKD-only','combined','dense','split'){
 $x=$a[$name];$y=$b[$name]
 if($y.Callbacks -lt 1200 -or $y.Peak -le 0){throw "$name has insufficient active callbacks"}
 if($y.Misses -ne 0){throw "$name has $($y.Misses) callback execution deadline misses"}
 if([math]::Abs($x.Peak-$y.Peak) -gt 0.02){throw "$name output peak changed beyond tolerance"}
 $limit=$x.Util*(1+$TolerancePct/100)+0.25
 if($y.Util -gt $limit){throw "$name utilization $($y.Util)% exceeds regression limit $limit%"}
 "{0}: {1:N3}% -> {2:N3}%, max {3:N4} ms, execution misses {4}, scheduling gaps {5}" -f $name,$x.Util,$y.Util,$y.MaxMs,$y.Misses,$y.Gaps
}