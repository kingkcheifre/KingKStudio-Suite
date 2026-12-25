param([string]$Asio="$PSScriptRoot/deps/asio",[string]$ISCC='ISCC.exe')
$ErrorActionPreference='Stop'
$Asio=(Resolve-Path $Asio).Path
if(!(Test-Path "$Asio/common/iasiodrv.h")){throw 'ASIO SDK root required'}
Push-Location $PSScriptRoot
try {
 & ./DAW/GetBank.ps1
 $stage=Join-Path (Split-Path $PSScriptRoot) pubbin
 if(Test-Path $stage){throw 'Use a fresh parent directory with no pubbin sibling'}
 New-Item -ItemType Directory "$stage/Standalone","$stage/VST3"|Out-Null
 foreach($key in 'DAW','KKV','KKG','KKD'){
  $project=@{DAW='KingKStudio';KKV='KingKVox';KKG='KingKGuitar';KKD='KingKDrums'}[$key]
  $build="../build/$key"
  cmake -S $key -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DKKS_ASIO_SDK=$Asio" "-DFETCHCONTENT_SOURCE_DIR_JUCE=$PSScriptRoot/deps/juce" "-DFETCHCONTENT_SOURCE_DIR_NAMCORE=$PSScriptRoot/deps/nam" -DKKD_CHECKS=ON -DKKG_CHECKS=ON
  if($LASTEXITCODE){throw "Configure $key"}
  cmake --build $build --parallel 2
  if($LASTEXITCODE){throw "Build $key"}
  $art="$build/$($project)_artefacts/Release"
  if($key -eq 'DAW'){
   Copy-Item "$art/KingKStudio DAW.exe" "$stage/Standalone"
   foreach($name in 'CrownGuitar','CrownBass'){
     Copy-Item "$build/$($name)_artefacts/Release/VST3/$name.vst3" "$stage/VST3" -Recurse
   }
  }
  else {
   Copy-Item "$art/Standalone/$project.exe" "$stage/Standalone"
   Copy-Item "$art/VST3/$project.vst3" "$stage/VST3" -Recurse
   if($key -eq "KKG"){Copy-Item "$art/VST3/KingKBass.vst3" "$stage/VST3" -Recurse}
  }
 }
 foreach($part in 'Compressor','Space'){
  $build="../build/$part"
  cmake -S $part -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release
  if($LASTEXITCODE){throw "Configure $part"}
  cmake --build $build --parallel 2
  if($LASTEXITCODE){throw "Build $part"}
  $names=@(if($part -eq 'Compressor'){@('Crown Compressor')}else{@('Crown Reverb','Crown Delay')})
  $targets=@(if($part -eq 'Compressor'){@('CrownCompressor')}else{@('CrownReverb','CrownDelay')})
  for($i=0;$i -lt $names.Count;$i++){
   Copy-Item "$build/$($targets[$i])_artefacts/Release/VST3/$($names[$i]).vst3" "$stage/VST3" -Recurse
  }
 }
 Push-Location mda
 try {
  & ./BuildMda.ps1
  if($LASTEXITCODE){throw "mda build"}
  Copy-Item ../../mb/VST3/Release/mda-vst3.vst3 "$stage/VST3" -Recurse
 }finally{Pop-Location}
 & "$env:WINDIR/Microsoft.NET/Framework64/v4.0.30319/csc.exe" /nologo /target:winexe /optimize+ "/win32icon:$PSScriptRoot/branding/KKS.ico" "/out:$stage/CrownUpdates.exe" /r:System.IO.Compression.dll,System.IO.Compression.FileSystem.dll,System.Drawing.dll,System.Windows.Forms.dll,System.Web.Extensions.dll "$PSScriptRoot/Updates/CrownUpdates.cs" "$PSScriptRoot/Updates/OnlineUpdate.cs" "$PSScriptRoot/Updates/VerifiedTransfer.cs" "$PSScriptRoot/Updates/CrocellExpansion.cs" "$PSScriptRoot/Updates/ExpansionCatalog.cs" "$PSScriptRoot/Updates/Discovery.cs"
 if($LASTEXITCODE){throw "Offline tool compile failed"}
 & $ISCC Suite.iss
 if($LASTEXITCODE){throw "Installer failed"}
}finally{Pop-Location}
