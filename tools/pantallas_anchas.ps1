# Arma versiones anchas de las pantallas de carga del BFME1 (imagen 4:3 en la parte de arriba, 1024x768, de
# una textura de 1024x1024). El juego estira esa zona a toda la pantalla, asi que se arma la imagen como debe
# verse en la pantalla (ancho x alto), con la original al centro sin estirar y los costados rellenos con la
# misma imagen agrandada, borrosa y oscurecida, y despues se comprime a lo ancho dentro de la zona 4:3.
# Uso: pantallas_anchas.ps1 -Entrada x.png -Salida x.tga [-Ancho 3440 -Alto 1440] [-Lado 2048]
param(
    [Parameter(Mandatory = $true)][string]$Entrada,
    [Parameter(Mandatory = $true)][string]$Salida,
    [int]$Ancho = 3440, [int]$Alto = 1440, [int]$Lado = 2048,
    [string]$Alfa = ""   # .png aparte con el alfa (BFME2/RotWK: titlescreenuserinterface.jpg + .png)
)
# Si -Salida termina en .dds se escribe DXT5 (gana al .jpg/.tga del juego); si no, .tga.
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
$src0 = [Drawing.Bitmap]::FromFile($Entrada)
$src = New-Object Drawing.Bitmap $src0.Width, $src0.Height, ([Drawing.Imaging.PixelFormat]::Format32bppArgb)
$gs = [Drawing.Graphics]::FromImage($src); $gs.DrawImage($src0, 0, 0, $src0.Width, $src0.Height); $gs.Dispose(); $src0.Dispose()
if ($Alfa) {
    $am = [Drawing.Bitmap]::FromFile($Alfa)
    for ($y = 0; $y -lt $src.Height; $y++) { for ($x = 0; $x -lt $src.Width; $x++) {
        $a = $am.GetPixel([int]($x * $am.Width / $src.Width), [int]($y * $am.Height / $src.Height)).A
        if ($a -lt 255) { $c = $src.GetPixel($x, $y); $src.SetPixel($x, $y, [Drawing.Color]::FromArgb($a, $c.R, $c.G, $c.B)) } } }
    $am.Dispose()
}
$zona = New-Object Drawing.Rectangle 0, 0, $src.Width, ([int]($src.Height * 0.75))  # 4:3 de arriba
$orig = $src.Clone($zona, [Drawing.Imaging.PixelFormat]::Format32bppArgb)

# 1) pantalla virtual
$pv = New-Object Drawing.Bitmap $Ancho, $Alto, ([Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g = [Drawing.Graphics]::FromImage($pv)
$g.InterpolationMode = 'HighQualityBicubic'
# fondo: la imagen cubriendo todo el ancho, borrosa (achicar mucho y volver a agrandar) y oscura
$chico = New-Object Drawing.Bitmap 48, 36
$gc = [Drawing.Graphics]::FromImage($chico); $gc.InterpolationMode = 'HighQualityBicubic'
$gc.DrawImage($orig, 0, 0, 48, 36); $gc.Dispose()
$altoFondo = [int]($Ancho * 3 / 4)
$g.DrawImage($chico, 0, [int](($Alto - $altoFondo) / 2), $Ancho, $altoFondo)
$oscuro = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(110, 0, 0, 0))
$g.FillRectangle($oscuro, 0, 0, $Ancho, $Alto)
# original al centro, sin estirar
$w43 = [int]($Alto * 4 / 3); $x0 = [int](($Ancho - $w43) / 2)
$g.DrawImage($orig, $x0, 0, $w43, $Alto)
# borde suave: degradado del fondo sobre los bordes de la original
$borde = [int]($w43 * 0.04)
foreach ($costado in 0, 1) {
    $r = if ($costado -eq 0) { New-Object Drawing.Rectangle $x0, 0, $borde, $Alto } else { New-Object Drawing.Rectangle ($x0 + $w43 - $borde), 0, $borde, $Alto }
    $c1 = [Drawing.Color]::FromArgb(150, 0, 0, 0); $c2 = [Drawing.Color]::FromArgb(0, 0, 0, 0)
    $lg = if ($costado -eq 0) { New-Object Drawing.Drawing2D.LinearGradientBrush $r, $c1, $c2, 0.0 } else { New-Object Drawing.Drawing2D.LinearGradientBrush $r, $c2, $c1, 0.0 }
    $g.FillRectangle($lg, $r)
}
$g.Dispose()

# 2) textura: la pantalla virtual comprimida dentro de la zona 4:3 (Lado x Lado*3/4); el resto negro
$tex = New-Object Drawing.Bitmap $Lado, $Lado, ([Drawing.Imaging.PixelFormat]::Format32bppArgb)
$gt = [Drawing.Graphics]::FromImage($tex)
$gt.Clear([Drawing.Color]::Black)
$gt.InterpolationMode = 'HighQualityBicubic'
$gt.PixelOffsetMode = 'HighQuality'
$gt.DrawImage($pv, (New-Object Drawing.Rectangle 0, 0, $Lado, ([int]($Lado * 3 / 4))), 0, 0, $Ancho, $Alto, 'Pixel')
$gt.Dispose()
# alfa: donde la original tenia transparencia (agujero del anillo animado) se conserva
$sx = $Lado / $Ancho * $w43 / $orig.Width; $sy = ($Lado * 3 / 4) / $orig.Height
$xo = $x0 * $Lado / $Ancho
for ($y = 0; $y -lt $orig.Height; $y += 1) {
    for ($x = 0; $x -lt $orig.Width; $x += 1) {
        $a = $orig.GetPixel($x, $y).A
        if ($a -lt 250) {
            $tx = [int]($xo + $x * $sx); $ty = [int]($y * $sy)
            for ($dy = 0; $dy -le [int]$sy; $dy++) { for ($dx = 0; $dx -le [int]$sx; $dx++) {
                $px = [Math]::Min($Lado - 1, $tx + $dx); $py = [Math]::Min($Lado - 1, $ty + $dy)
                $c = $tex.GetPixel($px, $py); $tex.SetPixel($px, $py, [Drawing.Color]::FromArgb($a, $c.R, $c.G, $c.B)) } }
        }
    }
}
$tmp = [IO.Path]::ChangeExtension($Salida, '.png')
$tex.Save($tmp, [Drawing.Imaging.ImageFormat]::Png)
$src.Dispose(); $orig.Dispose(); $pv.Dispose(); $tex.Dispose()
$tc = Join-Path (Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)) "texconv\texconv.exe"
if ([IO.Path]::GetExtension($Salida) -ieq '.dds') {
    & $tc -nologo -y -dx9 -f BC3_UNORM -m 0 -o (Split-Path -Parent $Salida) $tmp | Out-Null
} else {
    & $tc -nologo -y -ft tga -f B8G8R8A8_UNORM -o (Split-Path -Parent $Salida) $tmp | Out-Null
}
Remove-Item $tmp
"listo: $Salida"
