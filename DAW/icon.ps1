$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$dir=Join-Path $PSScriptRoot 'assets'
New-Item -ItemType Directory -Force $dir | Out-Null
$sizes=16,24,32,48,64,128,256
$data=@()
foreach($n in $sizes){
 $b=[Drawing.Bitmap]::new($n,$n)
 $g=[Drawing.Graphics]::FromImage($b)
 $g.SmoothingMode='AntiAlias'
 $g.ScaleTransform($n/256,$n/256)
 $gold=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(255,232,190,120))
 $ink=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(255,25,26,30))
 $g.FillPolygon($ink,[Drawing.Point[]]@('7,52','78,87','128,9','178,87','249,52','231,237','25,237'))
 $g.FillPolygon($gold,[Drawing.Point[]]@('21,71','82,105','128,30','174,105','235,71','224,145','32,145'))
 $g.FillRectangle($gold,34,156,188,62)
 $g.FillRectangle($ink,42,164,172,46)
 $j=0
 foreach($h in 16,34,24,39,20,29,36,14){$g.FillRectangle($gold,54+$j*20,187-$h/2,9,$h);$j++}
 if($n -eq 256){$b.Save("$dir/KKS.png",[Drawing.Imaging.ImageFormat]::Png)}
 $m=[IO.MemoryStream]::new()
 $b.Save($m,[Drawing.Imaging.ImageFormat]::Png)
 $data+=,($m.ToArray())
 $g.Dispose();$b.Dispose();$m.Dispose()
}
$w=[IO.BinaryWriter]::new([IO.File]::Create("$dir/KKS.ico"))
$w.Write([uint16]0);$w.Write([uint16]1);$w.Write([uint16]$sizes.Count)
$offset=6+16*$sizes.Count
for($i=0;$i -lt $sizes.Count;$i++){
 $w.Write([byte]($sizes[$i]%256));$w.Write([byte]($sizes[$i]%256));$w.Write([uint16]0)
 $w.Write([uint16]1);$w.Write([uint16]32);$w.Write([int]$data[$i].Length);$w.Write([int]$offset)
 $offset+=$data[$i].Length
}
foreach($bytes in $data){$w.Write([byte[]]$bytes)}
$w.Dispose()


