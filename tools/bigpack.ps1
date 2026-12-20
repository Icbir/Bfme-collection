# Igual que bigpack.py (sin Python): arma un .big (BIGF) con el contenido de una carpeta.
# Uso: bigpack.ps1 -Raiz <carpeta> -Salida <archivo.big>
param([Parameter(Mandatory = $true)][string]$Raiz, [Parameter(Mandatory = $true)][string]$Salida)
$ErrorActionPreference = "Stop"
$raiz = (Resolve-Path $Raiz).Path.TrimEnd('\')
$files = Get-ChildItem $raiz -Recurse -File | Sort-Object FullName | ForEach-Object {
    [pscustomobject]@{ Rel = $_.FullName.Substring($raiz.Length + 1); Path = $_.FullName; Size = [uint32]$_.Length } }
$enc = [Text.Encoding]::GetEncoding(28591)
function BE([uint32]$v) { [byte[]]@((($v -shr 24) -band 255), (($v -shr 16) -band 255), (($v -shr 8) -band 255), ($v -band 255)) }
$hdr = 16 + 8
foreach ($f in $files) { $hdr += 8 + $enc.GetByteCount($f.Rel) + 1 }
$fs = [IO.File]::Create($Salida)
$total = [uint32]$hdr; foreach ($f in $files) { $total += $f.Size }
$fs.Write([byte[]][char[]]'BIGF', 0, 4); $fs.Write([BitConverter]::GetBytes($total), 0, 4)
$fs.Write((BE $files.Count), 0, 4); $fs.Write((BE $hdr), 0, 4)
$off = [uint32]$hdr
foreach ($f in $files) {
    $fs.Write((BE $off), 0, 4); $fs.Write((BE $f.Size), 0, 4)
    $n = $enc.GetBytes($f.Rel); $fs.Write($n, 0, $n.Length); $fs.WriteByte(0)
    $off += $f.Size
}
$fs.Write([byte[]]@(0x4C, 0x32, 0x35, 0x33, 0, 0, 0, 0), 0, 8)
foreach ($f in $files) { $s = [IO.File]::OpenRead($f.Path); $s.CopyTo($fs); $s.Close() }
$fs.Close()
"$Salida : $($files.Count) archivos, $([int]($total / 1MB)) MB"
