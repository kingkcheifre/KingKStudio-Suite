$ErrorActionPreference='Stop'
$bank=Join-Path $PSScriptRoot 'FluidR3_GM.sf2'
$hash='74594E8F4250680ADF590507A306655A299935343583256F3B722C48A1BC1CB0'
if(Test-Path $bank){if((Get-FileHash $bank).Hash -ne $hash){throw 'Unexpected existing bank'};return}
$temp=New-Item -ItemType Directory -Path (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))
Push-Location $temp.FullName
try {
 curl.exe -fL 'https://deb.debian.org/debian/pool/main/f/fluid-soundfont/fluid-soundfont-gm_3.1-5.3_all.deb' -o fluid.deb
 if($LASTEXITCODE -or (Get-FileHash fluid.deb).Hash -ne '6F531493AC4E4D9772FD96B2488EA1790AF81C196135FBDD25997DA0781FC60E'){throw 'Download check failed'}
 tar.exe -xf fluid.deb data.tar.xz
 $source='./usr/share/sounds/sf2/FluidR3_GM.sf2'
 tar.exe -xf data.tar.xz $source
 if($LASTEXITCODE -or (Get-FileHash $source).Hash -ne $hash){throw 'Instrument bank check failed'}
 [IO.File]::Copy((Resolve-Path $source).Path,$bank,$false)
}finally{Pop-Location}
