# Original oscillator and noise synthesis. No input recordings.
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
Add-Type -TypeDefinition @"
using System;
using System.IO;
public static class Expansion102 {
 public static void Render(string file,int type,int index) {
  int rate=44100,n=rate*(type==0?2:1);
  var rng=new Random(714+index);double lp=0,f=55*Math.Pow(2,index/12.0),k=2*Math.PI;
  using(var b=new BinaryWriter(File.Create(file))){
   b.Write(0x46464952); b.Write(36+2*n);b.Write(0x45564157);b.Write(0x20746d66);b.Write(16);b.Write((short)1);b.Write((short)1);b.Write(rate);b.Write(rate*2);b.Write((short)2);b.Write((short)16);b.Write(0x61746164);b.Write(2*n);
   for(int i=0;i<n;i++){
    double t=(double)i/rate,u=(double)i/n,noise=rng.NextDouble()*2-1;
    lp+=(noise-lp)*(.02+.75*u*u);
    double a=type==0?u*u*(lp+.38*Math.Sin(k*f*(t+t*t*(index+1)))) :
      type==1?Math.Sin(k*f*(1.6*t+.03*(1-Math.Exp(-40*t))))*Math.Exp(-6*t)+noise*.23*Math.Exp(-85*t):
      type==2?Math.Tanh(1.7*Math.Sin(k*f*(t+.016*(1-Math.Exp(-70*t)))))*Math.Exp(-2*t):
      (Math.Sin(k*f*8*t)+.55*Math.Sin(k*f*12*t)+.3*Math.Sin(k*f*20.03*t))*Math.Exp(-4*t);
    b.Write((short)(26000*Math.Tanh(a)*Math.Min(1,i/60.0)*Math.Min(1,(n-i)/550.0)));
   }
  }
 }
}
"@
$root='KKS Factory 01'
foreach($line in Get-Content Factory-SHA256.txt){
 $sha,$rel=$line -split '  ',2
 if((Get-FileHash -LiteralPath "$root/$rel").Hash -ne $sha){throw $rel}
}
$groups='Risers','Toms','808s','Instrument One-shots'
$names='Aurora Lift','Granite Tom','Ember Sub','Halo Bell'
foreach($type in 0..3){
 $folder="$root/"+$groups[$type]
 [void][IO.Directory]::CreateDirectory((Join-Path $pwd $folder))
 foreach($i in 0,3,5,7){
  $file=Join-Path $pwd "$folder/$($names[$type]) $(@('A','C','D','E')[@(0,3,5,7).IndexOf($i)]).wav"
  if(!(Test-Path $file)){[Expansion102]::Render($file,$type,$i)}
 }
}
$manifest=foreach($f in Get-ChildItem $root -Recurse -Filter *.wav|Sort-Object FullName){
 $rel=[IO.Path]::GetRelativePath((Resolve-Path $root).Path,$f.FullName).Replace([char]92,[char]47)
 $src=if($f.BaseName -match '^(Aurora Lift|Granite Tom|Ember Sub|Halo Bell) '){'Expansion.ps1'}else{'Factory.py'}
 [ordered]@{originalFilename=$f.Name;path=$rel;author='KingKStudio';sourceURL="https://github.com/kingkcheifre/KingKStudio-Suite/blob/v1.0.2-beta.1/DAW/$src";license='AGPL-3.0-only';attribution='KingKStudio original synthesis. See COPYRIGHT.md';sha256=(Get-FileHash $f).Hash.ToLower()}
}
if($manifest.Count -ne 216){throw $manifest.Count}
$manifest|ConvertTo-Json|Set-Content SampleManifest.json
