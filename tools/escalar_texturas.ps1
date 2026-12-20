# Escala 2x con Real-ESRGAN las texturas del BFME1 (sacadas de textures.big + _patch222textures.big)
# y las deja como .dds sueltos en <juego>\art\textures (el motor SAGE prefiere los archivos sueltos a los
# .big y busca el .dds antes que el .tga/.jpg). Se deshace borrando esa carpeta.
#
# Uso: escalar_texturas.ps1 -Origen <carpeta art\textures extraida> -Info <info.tsv de texinfo.py>
#        -Ini <carpeta data\ini extraida> -Destino D:\BFME1\art\textures [-MaxLado 512]
# Se saltean: interfaz (texturas de mappedimages y las "apt*"), lados que no son potencia de 2,
# las de mas de MaxLado (ya son grandes), las de menos de 32 y los mapas de normales.
# Salida en formatos de D3D9: DXT1 si no hay alfa, DXT3/DXT5 como el original, con todos los mips.
param(
    [Parameter(Mandatory = $true)][string]$Origen,
    [Parameter(Mandatory = $true)][string]$Info,
    [Parameter(Mandatory = $true)][string]$Ini,
    [Parameter(Mandatory = $true)][string]$Destino,
    [int]$MaxLado = 512,
    [string]$Modelo = "realesrgan-x4plus"
)
$ErrorActionPreference = "Stop"
$her = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$texconv = Join-Path $her "texconv\texconv.exe"
$esrgan = Join-Path $her "realesrgan\realesrgan-ncnn-vulkan.exe"

$ui = @{}
Get-ChildItem (Join-Path $Ini "mappedimages") -Recurse -File | Select-String -Pattern '^\s*Texture\s*=\s*(\S+)' |
    ForEach-Object { $ui[[IO.Path]::GetFileNameWithoutExtension($_.Matches[0].Groups[1].Value.ToLower())] = 1 }

function Pot([int]$v) { return $v -ge 1 -and ($v -band ($v - 1)) -eq 0 }

$lista = @()
foreach ($r in (Import-Csv $Info -Delimiter "`t" -Header n, w, h, f)) {
    $w = [int]$r.w; $h = [int]$r.h; $base = [IO.Path]::GetFileNameWithoutExtension($r.n)
    if ($r.f -eq '?' -or $r.f -like 'RGB*') { continue }
    if ($base -like 'apt*' -or $ui.ContainsKey($base)) { continue }
    if (-not (Pot $w) -or -not (Pot $h)) { continue }
    if ([Math]::Max($w, $h) -gt $MaxLado -or [Math]::Min($w, $h) -lt 32) { continue }
    $alfa = switch -Wildcard ($r.f) { 'DXT1' { 'BC1_UNORM' } 'DXT3' { 'BC2_UNORM' } 'DXT5' { 'BC3_UNORM' } 'TGA32' { 'BC3_UNORM' } 'PNGA' { 'BC3_UNORM' } default { 'BC1_UNORM' } }
    $lista += [pscustomobject]@{ Archivo = (Join-Path $Origen $r.n); Base = $base; Fmt = $alfa; W = $w; H = $h }
}
# Si hay dos con el mismo nombre (x.tga y x.dds) queda la .dds (es la que el juego usa).
$lista = @($lista | Group-Object Base | ForEach-Object { ($_.Group | Sort-Object { [IO.Path]::GetExtension($_.Archivo) -ne '.dds' })[0] })
"$($lista.Count) texturas elegidas"

$tmp = Join-Path $env:TEMP ("bfme_escalar_" + [guid]::NewGuid().ToString("N").Substring(0, 8))
$png = Join-Path $tmp "png"; $grande = Join-Path $tmp "grande"; $dds = Join-Path $tmp "dds"
New-Item -ItemType Directory -Force $png, $grande, $dds, $Destino | Out-Null

foreach ($t in $lista) { & $texconv -nologo -y -ft png -f R8G8B8A8_UNORM -o $png $t.Archivo | Out-Null }

# Mapas de normales: promedio azul-violeta (R y G cerca de 128, B alto). Real-ESRGAN los arruina.
Add-Type -AssemblyName System.Drawing
$normales = 0
foreach ($t in @($lista)) {
    $p = Join-Path $png ($t.Base + ".png")
    if (-not (Test-Path $p)) { continue }
    $bmp = [System.Drawing.Bitmap]::FromFile($p)
    $n = 0; $sr = 0.0; $sg = 0.0; $sb = 0.0
    for ($y = 0; $y -lt 32; $y++) { for ($x = 0; $x -lt 32; $x++) {
        $c = $bmp.GetPixel([int][Math]::Floor(($x + 0.5) * $bmp.Width / 32), [int][Math]::Floor(($y + 0.5) * $bmp.Height / 32))
        $sr += $c.R; $sg += $c.G; $sb += $c.B; $n++ } }
    $bmp.Dispose()
    if ([Math]::Abs($sr / $n - 128) -lt 28 -and [Math]::Abs($sg / $n - 128) -lt 28 -and $sb / $n -gt 190) {
        Remove-Item $p; $lista = @($lista | Where-Object { $_ -ne $t }); $normales++
    }
}
"$normales mapas de normales salteados; quedan $($lista.Count)"

$ErrorActionPreference = "Continue"
# OJO: con -s 2 y el modelo x4 el RGB de las texturas con alfa sale en mosaicos rotos (el alfa no).
# Se agranda 4x y texconv lo achica a 2x.
& $esrgan -i $png -o $grande -n $Modelo -s 4 -f png 2>&1 | Out-Null
if ($LASTEXITCODE -ne 0) { throw "Real-ESRGAN fallo (codigo $LASTEXITCODE)" }

$hechas = 0
foreach ($t in $lista) {
    $e = Join-Path $grande ($t.Base + ".png")
    if (-not (Test-Path $e)) { "  sin salida: $($t.Base)"; continue }
    & $texconv -nologo -y --ignore-srgb -dx9 -f $t.Fmt -m 0 -w ($t.W * 2) -h ($t.H * 2) -if CUBIC -o $dds $e | Out-Null
    $o = Join-Path $dds ($t.Base + ".dds")
    if (Test-Path $o) { Move-Item -Force $o (Join-Path $Destino ($t.Base + ".dds")); $hechas++ } else { "  texconv no pudo con $($t.Base)" }
}
Remove-Item $tmp -Recurse -Force
"Listo: $hechas texturas en $Destino"
