param([switch]$Test)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/..").Path
$dir=if($Test){Join-Path $root ("QA/Update-"+[guid]::NewGuid().ToString('N'))}else{$root}
New-Item -ItemType Directory -Force $dir|Out-Null
$exe="$dir\CrownUpdates.exe"
[string[]]$options=if($Test){'/target:exe','/define:TEST'}else{'/target:winexe'}
& "$env:WINDIR/Microsoft.NET/Framework64/v4.0.30319/csc.exe" /nologo @options /optimize+ "/win32icon:$root\branding\KKS.ico" "/out:$exe" /r:System.IO.Compression.dll,System.IO.Compression.FileSystem.dll,System.Drawing.dll,System.Windows.Forms.dll "$PSScriptRoot\CrownUpdates.cs" "$PSScriptRoot\VerifiedTransfer.cs" "$PSScriptRoot\CrocellExpansion.cs" /r:System.Web.Extensions.dll "$PSScriptRoot\OnlineUpdate.cs" "$PSScriptRoot\ExpansionCatalog.cs" "$PSScriptRoot\Discovery.cs"
if($LASTEXITCODE){throw "Offline tool compile failed"}
if(!$Test){return}
$target='KingKStudio DAW\KingKStudio DAW.exe'
New-Item -ItemType Directory "$dir/KingKStudio DAW","$dir/pack/payload"|Out-Null
Set-Content "$dir/Crown.channel" 'KingKStudio.Crown|2.0.0'
Set-Content "$dir/$target" ('A'*1024)
Set-Content "$dir/User Project.kks" 'Preserve'
$payload="$dir/pack/payload/KingKStudio DAW.exe"
Set-Content $payload ('B'*1024)
$original=(Get-FileHash "$dir/$target").Hash.ToLower()
$next=(Get-FileHash $payload).Hash.ToLower()
$rsa=[Security.Cryptography.RSA]::Create(2048)
try{
  $rsa.ToXmlString($false)|Set-Content "$dir/test-public.xml"
  function New-TestPackage([string]$version,[string]$name,[bool]$corrupt=$false){
    $body="KingKStudio.Crown|2.0.0|$version|Local QA`n$target|$original|$next"
    $data=[Text.Encoding]::UTF8.GetBytes($body)
    $sig=$rsa.SignData($data,[Security.Cryptography.HashAlgorithmName]::SHA256,[Security.Cryptography.RSASignaturePadding]::Pkcs1)
    if($corrupt){$sig[0]=$sig[0] -bxor 1}
    [IO.File]::WriteAllBytes("$dir/pack/manifest.txt",$data)
    [IO.File]::WriteAllBytes("$dir/pack/manifest.sig",$sig)
    [IO.Compression.ZipFile]::CreateFromDirectory("$dir/pack","$dir/$name.kkpatch")
  }
  function Test-Update([string]$name,[bool]$pass,[string]$digest){
    $file=if($name -eq 'rollback'){'rollback'}else{"$dir/$name.kkpatch"}
    & $exe $file "$dir/test-public.xml"
    if(($LASTEXITCODE -eq 0) -ne $pass -or (Get-FileHash "$dir/$target").Hash -ne $digest -or (Get-Content "$dir/User Project.kks") -ne 'Preserve'){throw "$name failed"}
    Write-Output "PASS $name"
  }
  New-TestPackage '1.1.0' old
  New-TestPackage '2.1.0-beta' beta
  New-TestPackage '2.10.0' invalid $true
  New-TestPackage '2.10.0' signed
  New-TestPackage '2.10.0' cancel
  Set-Content $payload ('C'*1024)
  New-TestPackage '2.10.0' tampered
  foreach($name in 'old','beta','invalid','tampered'){Test-Update $name $false $original}
  Test-Update cancel $false $original
  if(Get-ChildItem -LiteralPath "$dir/Patch history" -Force){throw "Uncommitted staging data remains"}
  Test-Update signed $true $next
  Test-Update signed $false $next
  Test-Update rollback $true $original
}finally{$rsa.Dispose()}

