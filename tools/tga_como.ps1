# Escribe una imagen como .tga sin comprimir con el mismo formato que una .tga de referencia del juego
# (bits por pixel y origen abajo-izquierda/arriba-izquierda), para que el motor la lea igual que la original.
# Uso: tga_como.ps1 -Imagen x.png|x.tga -Referencia original.tga -Salida y.tga
param([Parameter(Mandatory = $true)][string]$Imagen, [Parameter(Mandatory = $true)][string]$Referencia,
      [Parameter(Mandatory = $true)][string]$Salida)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
$ref = [IO.File]::ReadAllBytes($Referencia)
$bpp = $ref[16]; $desc = $ref[17]; $arriba = ($desc -band 0x20) -ne 0
if ([IO.Path]::GetExtension($Imagen) -ieq '.tga') {
    $tmp = [IO.Path]::ChangeExtension([IO.Path]::GetTempFileName(), '.png')
    $tc = Join-Path (Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)) "texconv\texconv.exe"
    & $tc -nologo -y -ft png -o (Split-Path $tmp) $Imagen | Out-Null
    $Imagen = Join-Path (Split-Path $tmp) ([IO.Path]::GetFileNameWithoutExtension($Imagen) + '.png')
}
$bmp = [Drawing.Bitmap]::FromFile($Imagen)
$w = $bmp.Width; $h = $bmp.Height
$rect = New-Object Drawing.Rectangle 0, 0, $w, $h
$data = $bmp.LockBits($rect, 'ReadOnly', [Drawing.Imaging.PixelFormat]::Format32bppArgb)
$px = New-Object byte[] ($w * $h * 4)
[Runtime.InteropServices.Marshal]::Copy($data.Scan0, $px, 0, $px.Length)
$bmp.UnlockBits($data); $bmp.Dispose()
$bp = [int]($bpp / 8)
$out = New-Object byte[] (18 + $w * $h * $bp)
$out[2] = 2
$out[12] = $w -band 0xFF; $out[13] = $w -shr 8; $out[14] = $h -band 0xFF; $out[15] = $h -shr 8
$out[16] = $bpp; $out[17] = $desc
$o = 18
for ($y = 0; $y -lt $h; $y++) {
    $sy = if ($arriba) { $y } else { $h - 1 - $y }
    $row = $sy * $w * 4
    for ($x = 0; $x -lt $w; $x++) {
        $i = $row + $x * 4  # BGRA
        $out[$o] = $px[$i]; $out[$o + 1] = $px[$i + 1]; $out[$o + 2] = $px[$i + 2]
        if ($bp -eq 4) { $out[$o + 3] = $px[$i + 3] }
        $o += $bp
    }
}
[IO.File]::WriteAllBytes($Salida, $out)
"listo: $Salida ($w x $h, $bpp bits, origen $(if ($arriba) {'arriba'} else {'abajo'}))"
