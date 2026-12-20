# Builds CrearIso.exe (small ISO 9660 + Joliet writer used to package the collection).
#   CrearIso.exe /lista:<file> /salida:<iso> [/etiqueta:<label>]
#   Each line of the list file:  <path inside the ISO>|<source folder or file>
$ErrorActionPreference = 'Stop'
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
New-Item -ItemType Directory -Force "$PSScriptRoot\bin" | Out-Null
& $csc /nologo /target:exe /optimize+ /codepage:65001 "/out:$PSScriptRoot\bin\CrearIso.exe" "$PSScriptRoot\CrearIso.cs"
if ($LASTEXITCODE -ne 0) { throw "csc failed ($LASTEXITCODE)" }
