# Texturas del BFME1 que vienen en par .jpg (color) + .png (mascara de color de equipo / alfa): el motor solo
# carga el .png si encuentra el .jpg (si hay un .dds con el mismo nombre, usa el .dds y no carga el .png).
# Este script borra los .dds de esos pares en el destino y deja .jpg y .png escalados 2x con Real-ESRGAN.
# Uso: escalar_pares.ps1 -Origen <art\textures extraida> -Destino D:\BFME1\art\textures
param([Parameter(Mandatory = $true)][string]$Origen, [Parameter(Mandatory = $true)][string]$Destino)
$ErrorActionPreference = "Stop"
$her = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$texconv = Join-Path $her "texconv\texconv.exe"
$esrgan = Join-Path $her "realesrgan\realesrgan-ncnn-vulkan.exe"
Add-Type -AssemblyName System.Drawing

$jpg = Get-ChildItem $Origen -Filter *.jpg | % BaseName
$png = Get-ChildItem $Origen -Filter *.png | % BaseName
$pares = @($jpg | ? { $png -contains $_ })
$tmp = Join-Path $env:TEMP ("bfme_pares_" + [guid]::NewGuid().ToString("N").Substring(0, 8))
$in = Join-Path $tmp "in"; $out = Join-Path $tmp "out"
New-Item -ItemType Directory -Force $in, $out | Out-Null
$lista = @()
foreach ($b in $pares) {
    $i = [Drawing.Image]::FromFile((Join-Path $Origen "$b.jpg")); $w = $i.Width; $h = $i.Height; $i.Dispose()
    if ([Math]::Max($w, $h) -gt 512 -or [Math]::Min($w, $h) -lt 16) {
        # grande o diminuta: se deja la original (y se borra el .dds si quedo de antes)
        Remove-Item (Join-Path $Destino "$b.dds") -ErrorAction SilentlyContinue
        continue
    }
    Copy-Item (Join-Path $Origen "$b.jpg") (Join-Path $in "$b`_c.jpg")
    & $texconv -nologo -y -ft png -f R8G8B8A8_UNORM -o $in (Join-Path $Origen "$b.png") | Out-Null
    Rename-Item (Join-Path $in "$b.png") "$b`_a.png"
    $lista += [pscustomobject]@{ Base = $b; W = $w; H = $h }
}
"$($lista.Count) pares para escalar"
$ErrorActionPreference = "Continue"
& $esrgan -i $in -o $out -n realesrgan-x4plus -s 4 -f png 2>&1 | Out-Null
$ok = 0
foreach ($t in $lista) {
    $c = Join-Path $out "$($t.Base)_c.png"; $a = Join-Path $out "$($t.Base)_a.png"
    if (-not (Test-Path $c) -or -not (Test-Path $a)) { "  sin salida: $($t.Base)"; continue }
    # 4x -> 2x
    foreach ($f in $c, $a) {
        $src = [Drawing.Bitmap]::FromFile($f)
        $dst = New-Object Drawing.Bitmap ($t.W * 2), ($t.H * 2), ([Drawing.Imaging.PixelFormat]::Format32bppArgb)
        $g = [Drawing.Graphics]::FromImage($dst); $g.InterpolationMode = 'HighQualityBicubic'; $g.PixelOffsetMode = 'HighQuality'
        $g.CompositingMode = 'SourceCopy'
        $g.DrawImage($src, 0, 0, $t.W * 2, $t.H * 2); $g.Dispose(); $src.Dispose()
        if ($f -eq $c) {
            $enc = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | ? MimeType -eq 'image/jpeg'
            $ep = New-Object Drawing.Imaging.EncoderParameters 1
            $ep.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), 95L
            $rgb = New-Object Drawing.Bitmap $dst.Width, $dst.Height, ([Drawing.Imaging.PixelFormat]::Format24bppRgb)
            $g2 = [Drawing.Graphics]::FromImage($rgb); $g2.DrawImage($dst, 0, 0, $dst.Width, $dst.Height); $g2.Dispose()
            $rgb.Save((Join-Path $Destino "$($t.Base).jpg"), $enc, $ep); $rgb.Dispose()
        } else {
            $dst.Save((Join-Path $Destino "$($t.Base).png"), [Drawing.Imaging.ImageFormat]::Png)
        }
        $dst.Dispose()
    }
    Remove-Item (Join-Path $Destino "$($t.Base).dds") -ErrorAction SilentlyContinue
    $ok++
}
Remove-Item $tmp -Recurse -Force
"listo: $ok pares escalados en $Destino"
