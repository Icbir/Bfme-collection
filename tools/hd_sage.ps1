# Rehace el paquete de texturas HD de un juego (ver hd_sage.py). No instala nada.
# Uso: hd_sage.ps1 -Juego BFME1|BFME2|RotWK   -> F:\gow2port\bfme_trabajo\hd\<juego>\<nombre del paquete>.big
param([Parameter(Mandatory = $true)][string]$Juego, [string]$Base = "F:\gow2port\bfme_trabajo\hd")
$aqui = Split-Path -Parent $MyInvocation.MyCommand.Path
$her = Split-Path -Parent $aqui
$w = Join-Path $Base $Juego
$wl = "/mnt/" + $w.Substring(0, 1).ToLower() + $w.Substring(2).Replace('\', '/')
$py = "/mnt/f/gow2port/herramientas/bfme"
New-Item -ItemType Directory -Force "$w\in", "$w\out", "$w\raiz" | Out-Null
wsl -d Ubuntu -e python3 "$py/hd_sage.py" preparar $Juego $wl
& "$her\realesrgan\realesrgan-ncnn-vulkan.exe" -i "$w\in" -o "$w\out" -n realesrgan-x4plus -s 4 -f png 2>&1 | Out-File "$w\esrgan.log"
"Real-ESRGAN: $((Get-ChildItem "$w\out" -Filter *.png).Count) imagenes"
wsl -d Ubuntu -e python3 "$py/hd_sage.py" terminar $Juego $wl
foreach ($d in Get-ChildItem $w -Directory -Filter 'dds_*') {
    $f = $d.Name.Substring(4); $o = "$w\listo_$f"
    New-Item -ItemType Directory -Force $o | Out-Null
    & "$her\texconv\texconv.exe" -nologo -y --ignore-srgb -dx9 -sepalpha -f $f -m 0 -o $o "$($d.FullName)\*.tga" | Out-File "$w\texconv_$f.log"
    foreach ($x in Get-ChildItem $o -Filter *.dds) { [IO.File]::Move($x.FullName, "$w\raiz\" + $x.Name.Replace('~', '\'), $true) }
}
wsl -d Ubuntu -e python3 "$py/hd_sage.py" verificar $Juego $wl
$n = if ($Juego -eq 'BFME1') { '!!bfme_texturas_hd.big' } else { '!!!!!!!!!bfme_texturas_hd.big' }
wsl -d Ubuntu -e python3 "$py/bigpack.py" "$wl/raiz" "$wl/$n"
