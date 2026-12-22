# Draws setup.ico from the shapes of pebble-shell-logo.svg. Only needed if the logo changes.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$pngs=foreach($s in 16,20,24,32,48,64,256){
 $b=New-Object Drawing.Bitmap $s,$s
 $g=[Drawing.Graphics]::FromImage($b);$g.SmoothingMode='AntiAlias';$g.PixelOffsetMode='HighQuality';$g.ScaleTransform($s/512,$s/512)
 $r=New-Object Drawing.Drawing2D.GraphicsPath
 foreach($a in @(0,0,180),@(272,0,270),@(272,272,0),@(0,272,90)){$r.AddArc($a[0],$a[1],240,240,$a[2],90)};$r.CloseFigure()
 $g.FillPath((New-Object Drawing.SolidBrush ([Drawing.ColorTranslator]::FromHtml('#2A2433'))),$r)
 $c=[Drawing.ColorTranslator]::FromHtml('#D4B6F7')
 $p=New-Object Drawing.Drawing2D.GraphicsPath
 $q=96,278,96,202,108,134,134,124,156,116,184,152,200,176,234,166,278,166,312,176,328,152,356,116,378,124,404,134,416,202,416,278,416,352,348,394,256,394,164,394,96,352,96,278
 $pts=for($i=0;$i -lt $q.Count;$i+=2){New-Object Drawing.PointF $q[$i],$q[$i+1]}
 $p.AddBeziers([Drawing.PointF[]]$pts);$p.CloseFigure()
 $pen=New-Object Drawing.Pen $c,$(if($s -le 24){40}else{28});$pen.LineJoin='Round';$g.DrawPath($pen,$p)
 $e=if($s -le 24){26}else{19};$br=New-Object Drawing.SolidBrush $c
 foreach($x in 198,314){$g.FillEllipse($br,$x-$e,284-$e,2*$e,2*$e)}
 $m=New-Object IO.MemoryStream;$b.Save($m,[Drawing.Imaging.ImageFormat]::Png);,@($s,$m.ToArray())
}
$o=New-Object IO.MemoryStream;$w=New-Object IO.BinaryWriter $o
$w.Write([uint16]0);$w.Write([uint16]1);$w.Write([uint16]$pngs.Count);$off=6+16*$pngs.Count
foreach($x in $pngs){$d=$x[0]%256;$w.Write([byte]$d);$w.Write([byte]$d);$w.Write([uint16]0);$w.Write([uint16]1);$w.Write([uint16]32);$w.Write([uint32]$x[1].Length);$w.Write([uint32]$off);$off+=$x[1].Length}
foreach($x in $pngs){$w.Write([byte[]]$x[1])}
[IO.File]::WriteAllBytes("$PSScriptRoot\setup.ico",$o.ToArray())
