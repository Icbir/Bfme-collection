# Builds Instalar.exe from source with the C# compiler that ships with Windows (.NET Framework 4.x).
# No Visual Studio needed. Output: installer\bin\Instalar.exe
#   powershell -ExecutionPolicy Bypass -File installer\build.ps1
# Optional: put an .ico file at installer\icon.ico to give the exe an icon.
$ErrorActionPreference = 'Stop'
$src = $PSScriptRoot
$out = Join-Path $src 'bin'
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (-not (Test-Path $csc)) { $csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework\v4.0.30319\csc.exe' }
New-Item -ItemType Directory -Force $out | Out-Null
$args = @('/nologo', '/target:winexe', '/optimize+', '/codepage:65001',
          '/r:System.dll', '/r:System.Core.dll', '/r:System.Drawing.dll', '/r:System.Windows.Forms.dll',
          "/win32manifest:$src\app.manifest", "/out:$out\Instalar.exe")
if (Test-Path "$src\icon.ico") { $args += "/win32icon:$src\icon.ico" }
& $csc @args "$src\ColeccionBFME.cs" "$src\AssemblyInfo.cs"
if ($LASTEXITCODE -ne 0) { throw "csc failed ($LASTEXITCODE)" }
Get-FileHash "$out\Instalar.exe" -Algorithm SHA256 | Format-List Path, Hash
