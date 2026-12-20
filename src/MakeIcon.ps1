Add-Type -AssemblyName System.Drawing
$ErrorActionPreference='Stop'
$icons=@()
foreach ($size in @(16,20,24,32,40,48,64,128,256)){
 $bmp=[Drawing.Bitmap]::new($size,$size)
 $g=[Drawing.Graphics]::FromImage($bmp)
 $g.SmoothingMode='AntiAlias'
 $g.ScaleTransform($size/64.0,$size/64.0)
 $bg=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(21,39,53))
 $light=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(90,236,195))
 $b=[Drawing.Drawing2D.GraphicsPath]::new()
 foreach($p in @(@(1,1,180),@(37,1,270),@(37,37,0),@(1,37,90))){
   $b.AddArc($p[0],$p[1],26,26,$p[2],90)
 }
 $b.CloseFigure(); $g.FillPath($bg,$b)
 foreach($bar in @(@(12,25,14),@(23,15,34),@(34,20,24),@(45,10,44))){
   $x,$y,$h=$bar
   $g.FillRectangle($light,$x,($y+3),7,($h-6))
   $g.FillEllipse($light,$x,$y,7,7)
   $g.FillEllipse($light,$x,($y+$h-7),7,7)
 }
 $mem=[IO.MemoryStream]::new()
 $bmp.Save($mem,[Drawing.Imaging.ImageFormat]::Png)
 $icons += [pscustomobject]@{px=($size%256);data=$mem.ToArray()}
 $mem.Dispose();$g.Dispose();$b.Dispose();$light.Dispose();$bg.Dispose();$bmp.Dispose()
}
$w=[IO.BinaryWriter]::new([IO.File]::Create((Join-Path $PSScriptRoot 'EdgeVolume.ico')))
try {
 $w.Write([uint16]0);$w.Write([uint16]1);$w.Write([uint16]$icons.Count)
 $ofs=6+16*$icons.Count
 foreach($i in $icons){
  $w.Write([byte]$i.px);$w.Write([byte]$i.px);$w.Write([uint16]0)
  $w.Write([uint16]1);$w.Write([uint16]32);$w.Write([uint32]$i.data.Length);$w.Write([uint32]$ofs)
  $ofs += $i.data.Length
 }
 foreach($i in $icons){$w.Write([byte[]]$i.data)}
} finally {$w.Close()}
