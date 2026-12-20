param($e,$s)
# 16:9 (arriba, 3/4 del alto) -> 21:9: original al centro, costados con la imagen espejada, comprimido en la misma zona
Add-Type -AssemblyName System.Drawing
$o=[Drawing.Bitmap]::new($e); $z=$o.Clone([Drawing.Rectangle]::new(0,0,$o.Width,[int]($o.Height*.75)),'Format24bppRgb')
$m=$z.Clone(); $m.RotateFlip('RotateNoneFlipX')
$v=[Drawing.Bitmap]::new(3440,1440,'Format24bppRgb'); $g=[Drawing.Graphics]::FromImage($v); $g.InterpolationMode='HighQualityBicubic'; $g.PixelOffsetMode='HighQuality'
$ia=[Drawing.Imaging.ImageAttributes]::new(); $ia.SetWrapMode('TileFlipXY')
foreach($p in @(@($m,-2120),@($m,3000),@($z,440))){ $g.DrawImage($p[0],[Drawing.Rectangle]::new($p[1],0,2560,1440),0,0,$z.Width,$z.Height,'Pixel',$ia) }
$g.Dispose()
$t=[Drawing.Bitmap]::new(4096,4096,'Format32bppArgb'); $g=[Drawing.Graphics]::FromImage($t); $g.Clear('Black'); $g.InterpolationMode='HighQualityBicubic'; $g.PixelOffsetMode='HighQuality'
$g.DrawImage($v,[Drawing.Rectangle]::new(0,0,4096,3072),0,0,3440,1440,'Pixel',$ia); $g.Dispose()
$n=[IO.Path]::ChangeExtension($s,'.png'); $t.Save($n); $v.Save($s+'.vista.png')
& F:\gow2port\herramientas\texconv\texconv.exe -nologo -y -dx9 -f BC3_UNORM -m 0 -o (Split-Path $s) $n | Out-Null; Remove-Item $n