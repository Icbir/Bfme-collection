# Escala 2x con Real-ESRGAN las texturas de un juego SAGE (BFME/BFME2/RotWK) extraidas de los .big, respetando
# las subcarpetas (BFME2 usa art\compiledtextures\xx\). El motor busca <nombre>.dds, despues .tga y despues
# .jpg (+ .png con la mascara de color de equipo, solo si encontro el .jpg). Por eso:
#   - pares .jpg + .png  -> se escalan los dos y se dejan como .jpg + .png
#   - el resto           -> .dds (DXT1 si no tiene alfa, DXT3/DXT5 como el original)
# Se saltean: interfaz (mappedimages, apt*), lados no potencia de 2, mayores a MaxLado, menores a 32,
# mapas de normales (por color) y formatos raros.
# Uso: escalar_arbol.ps1 -Origen <raiz extraida> -Info <info.tsv de texinfo.py> -Destino <raiz en el juego>
#        [-Ini <data\ini extraido, para saltear la interfaz>] [-MaxLado 256]
param(
    [Parameter(Mandatory = $true)][string]$Origen,
    [Parameter(Mandatory = $true)][string]$Info,
    [Parameter(Mandatory = $true)][string]$Destino,
    [string]$Ini = "",
    [int]$MaxLado = 256
)
$ErrorActionPreference = "Stop"
$her = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$texconv = Join-Path $her "texconv\texconv.exe"
$esrgan = Join-Path $her "realesrgan\realesrgan-ncnn-vulkan.exe"
Add-Type -AssemblyName System.Drawing

$ui = @{}
if ($Ini -and (Test-Path (Join-Path $Ini "mappedimages"))) {
    Get-ChildItem (Join-Path $Ini "mappedimages") -Recurse -File | Select-String -Pattern '^\s*Texture\s*=\s*(\S+)' |
        ForEach-Object { $ui[[IO.Path]::GetFileNameWithoutExtension($_.Matches[0].Groups[1].Value.ToLower())] = 1 }
}
function Pot([int]$v) { return $v -ge 1 -and ($v -band ($v - 1)) -eq 0 }

$filas = Import-Csv $Info -Delimiter "`t" -Header n, w, h, f, b
# pares jpg+png por carpeta
$existe = @{}
foreach ($r in $filas) { $existe[$r.n.ToLower()] = $r }
$lista = @(); $vistos = @{}
foreach ($r in $filas) {
    $rel = $r.n; $dir = [IO.Path]::GetDirectoryName($rel); $base = [IO.Path]::GetFileNameWithoutExtension($rel).ToLower()
    $ext = [IO.Path]::GetExtension($rel).ToLower()
    $clave = "$dir/$base"
    if ($vistos.ContainsKey($clave)) { continue }
    $w = [int]$r.w; $h = [int]$r.h
    if ($r.f -eq '?' -or $r.f -like 'RGB*' -or $r.f -in 'TGA8', 'TGA16') { continue }
    if ($base -like 'apt*' -or $ui.ContainsKey($base)) { continue }
    if (-not (Pot $w) -or -not (Pot $h)) { continue }
    if ([Math]::Max($w, $h) -gt $MaxLado -or [Math]::Min($w, $h) -lt 32) { continue }
    $relBase = if ($dir) { "$dir/$base" } else { $base }
    $jpg = $existe["$relBase.jpg".TrimStart('/')]; $png = $existe["$relBase.png".TrimStart('/')]
    $dds = $existe["$relBase.dds".TrimStart('/')]; $tga = $existe["$relBase.tga".TrimStart('/')]
    $vistos[$clave] = 1
    if ($dds) { $src = $dds } elseif ($tga) { $src = $tga } elseif ($jpg) { $src = $jpg } else { continue }
    $par = (-not $dds -and -not $tga -and $jpg -and $png)
    $fmt = switch -Wildcard ($src.f) { 'DXT1' { 'BC1_UNORM' } 'DXT3' { 'BC2_UNORM' } 'DXT5' { 'BC3_UNORM' } 'TGA32' { 'BC3_UNORM' } default { 'BC1_UNORM' } }
    $plano = ($relBase -replace '[\\/]', '~~')
    $lista += [pscustomobject]@{ Src = (Join-Path $Origen $src.n); Png = $(if ($par) { Join-Path $Origen $png.n } else { $null });
        RelBase = $relBase; Plano = $plano; Fmt = $fmt; W = $w; H = $h; Par = $par }
}
"$($lista.Count) texturas elegidas ($(@($lista | ? Par).Count) pares jpg+png)"

$tmp = Join-Path $env:TEMP ("sage_escalar_" + [guid]::NewGuid().ToString("N").Substring(0, 8))
$in = Join-Path $tmp "in"; $out = Join-Path $tmp "out"; $dd = Join-Path $tmp "dds"
New-Item -ItemType Directory -Force $in, $out, $dd | Out-Null
foreach ($t in $lista) {
    & $texconv -nologo -y -ft png -f R8G8B8A8_UNORM -o $in $t.Src | Out-Null
    $p = Join-Path $in ([IO.Path]::GetFileNameWithoutExtension($t.Src) + ".png")
    if (Test-Path $p) { Move-Item -Force $p (Join-Path $in ($t.Plano + "~c.png")) }
    if ($t.Par) {
        & $texconv -nologo -y -ft png -f R8G8B8A8_UNORM -o $dd $t.Png | Out-Null
        $p2 = Join-Path $dd ([IO.Path]::GetFileNameWithoutExtension($t.Png) + ".png")
        if (Test-Path $p2) { Move-Item -Force $p2 (Join-Path $in ($t.Plano + "~a.png")) }
    }
}
# mapas de normales (azul-violeta): fuera
$normales = 0
foreach ($t in @($lista)) {
    if ($t.Par) { continue }
    $p = Join-Path $in ($t.Plano + "~c.png")
    if (-not (Test-Path $p)) { continue }
    $bmp = [Drawing.Bitmap]::FromFile($p)
    $n = 0; $sr = 0.0; $sg = 0.0; $sb = 0.0
    for ($y = 0; $y -lt 16; $y++) { for ($x = 0; $x -lt 16; $x++) {
        $c = $bmp.GetPixel([int][Math]::Floor(($x + 0.5) * $bmp.Width / 16), [int][Math]::Floor(($y + 0.5) * $bmp.Height / 16))
        $sr += $c.R; $sg += $c.G; $sb += $c.B; $n++ } }
    $bmp.Dispose()
    if ([Math]::Abs($sr / $n - 128) -lt 28 -and [Math]::Abs($sg / $n - 128) -lt 28 -and $sb / $n -gt 190) {
        Remove-Item $p; $lista = @($lista | ? { $_ -ne $t }); $normales++
    }
}
"$normales mapas de normales salteados"
$ErrorActionPreference = "Continue"
# OJO: con -s 2 y el modelo x4 el RGB de las texturas con alfa sale roto: 4x y despues se achica.
& $esrgan -i $in -o $out -n realesrgan-x4plus -s 4 -f png 2>&1 | Out-Null
$ErrorActionPreference = "Stop"
$enc = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | ? MimeType -eq 'image/jpeg'
$ok = 0
foreach ($t in $lista) {
    $c = Join-Path $out ($t.Plano + "~c.png")
    if (-not (Test-Path $c)) { "  sin salida: $($t.RelBase)"; continue }
    $destDir = Join-Path $Destino ([IO.Path]::GetDirectoryName($t.RelBase))
    New-Item -ItemType Directory -Force $destDir | Out-Null
    $nombre = [IO.Path]::GetFileName($t.RelBase)
    if ($t.Par) {
        $a = Join-Path $out ($t.Plano + "~a.png")
        if (-not (Test-Path $a)) { "  sin mascara: $($t.RelBase)"; continue }
        foreach ($f in $c, $a) {
            $src = [Drawing.Bitmap]::FromFile($f)
            $dst = New-Object Drawing.Bitmap ($t.W * 2), ($t.H * 2), ([Drawing.Imaging.PixelFormat]::Format32bppArgb)
            $g = [Drawing.Graphics]::FromImage($dst); $g.InterpolationMode = 'HighQualityBicubic'; $g.PixelOffsetMode = 'HighQuality'; $g.CompositingMode = 'SourceCopy'
            $g.DrawImage($src, 0, 0, $t.W * 2, $t.H * 2); $g.Dispose(); $src.Dispose()
            if ($f -eq $c) {
                $ep = New-Object Drawing.Imaging.EncoderParameters 1
                $ep.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), 95L
                $rgb = New-Object Drawing.Bitmap $dst.Width, $dst.Height, ([Drawing.Imaging.PixelFormat]::Format24bppRgb)
                $g2 = [Drawing.Graphics]::FromImage($rgb); $g2.DrawImage($dst, 0, 0, $dst.Width, $dst.Height); $g2.Dispose()
                $rgb.Save((Join-Path $destDir "$nombre.jpg"), $enc, $ep); $rgb.Dispose()
            } else {
                $dst.Save((Join-Path $destDir "$nombre.png"), [Drawing.Imaging.ImageFormat]::Png)
            }
            $dst.Dispose()
        }
    } else {
        & $texconv -nologo -y --ignore-srgb -dx9 -f $t.Fmt -m 0 -w ($t.W * 2) -h ($t.H * 2) -if CUBIC -o $dd $c | Out-Null
        $o = Join-Path $dd ($t.Plano + "~c.dds")
        if (-not (Test-Path $o)) { "  texconv no pudo con $($t.RelBase)"; continue }
        Move-Item -Force $o (Join-Path $destDir "$nombre.dds")
    }
    $ok++
}
Remove-Item $tmp -Recurse -Force
"Listo: $ok texturas en $Destino"
