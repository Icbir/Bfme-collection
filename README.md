# BFME Collection (Colección BFME)

Source code for the BFME Collection: an installer/launcher and a set of enhancements for
**The Battle for Middle-earth**, **The Battle for Middle-earth II**, **The Rise of the Witch-king**
and **Age of the Ring**:

- native widescreen / ultrawide resolution with menus and HUD kept at their real proportions
- HD textures (2x upscale with Real-ESRGAN)
- 60+ fps (BFME1 patch 2.22 frame pacing; SAGE-Unlocked for BFME2 / RotWK / AotR)
- WASD + Q/E camera, higher zoom limit, readable subtitles, smoother character models (BFME1)
- one launcher for the four games, in Spanish or English

Everything in this repository was written for this project. **No game files are included**: the games,
their `.big` archives, textures, maps, music and videos belong to Electronic Arts and are not distributed here.

> Code comments are in Spanish. Issues and pull requests in English or Spanish are welcome.

## Repository layout

| Folder | What it is | Builds |
|---|---|---|
| `installer/` | `ColeccionBFME.cs`: the installer **and** the launcher (same exe). C# / WinForms, .NET Framework 4. | `Instalar.exe` |
| `d3d9-bfme1/` | Proxy `d3d9.dll` for BFME1 2.22 (widescreen menus, camera, frame pacing, HD terrain, smoother characters) and a tiny `dinput8.dll` that fixes a startup crash of 2.22. C++. | `d3d9.dll`, `dinput8.dll` |
| `d3d9-bfme2-rotwk-aotr/` | Proxy `d3d9.dll` for BFME2 1.06, RotWK 2.02 and Age of the Ring 10. C++. | `d3d9.dll` |
| `packages-config/` | The `bfme_fix.ini` settings shipped with each game, and the package notes (`LEEME.txt`, Spanish + English). | – |
| `tools/` | Scripts used to build the content packages: read/write `.big` archives, texture upscaling pipeline, widescreen loading screens, Spanish text merge/translation. Python 3 / PowerShell. | – |
| `iso-builder/` | `CrearIso.cs`: small ISO 9660 + Joliet writer used to package the installer. | `CrearIso.exe` |

## Building

### Instalar.exe (no Visual Studio needed)

Windows already includes the C# compiler for .NET Framework 4:

```powershell
powershell -ExecutionPolicy Bypass -File installer\build.ps1
```

The exe is written to `installer\bin\Instalar.exe` and its SHA-256 is printed.

### d3d9.dll / dinput8.dll

Needs the Visual Studio 2022 Build Tools (C++ workload). The games are 32-bit, so build x86.
From an **x86 Native Tools Command Prompt**:

```bat
cd d3d9-bfme1
cl /nologo /O2 /MT /EHsc /LD d3d9proxy.cpp /Fe:d3d9.dll /link /DEF:d3d9.def user32.lib winmm.lib
cl /nologo /O2 /MT /LD dinput8_arranque.cpp /Fe:dinput8.dll /link /DEF:dinput8.def user32.lib

cd ..\d3d9-bfme2-rotwk-aotr
cl /nologo /O2 /MT /EHsc /LD d3d9proxy.cpp /Fe:d3d9.dll /link /DEF:d3d9.def user32.lib winmm.lib
```

(`compilar.cmd` in each folder does the same, assuming the default Build Tools path.)

### Automatic builds

`.github/workflows/build.yml` builds all of the above on a clean GitHub-hosted Windows machine on every push
and publishes the binaries with a `SHA256SUMS.txt`, so you can download them from the Actions tab instead of
trusting a file someone sent you.

## About antivirus warnings

Some scanners flag `Instalar.exe` (for example `IL:Trojan.MSIL.Zilla`, a generic machine-learning detection for
.NET programs). It is a false positive. The source has no obfuscation, no packer and no anti-debugging code;
you can check it and build it yourself. What makes heuristic scanners nervous is normal installer behaviour,
all of it visible in `installer/ColeccionBFME.cs`:

- it asks for administrator rights (`app.manifest`), because the games read their install path from `HKLM\SOFTWARE\Electronic Arts`;
- it writes those registry keys, the Windows XP SP3 compatibility flag (`AppCompatFlags\Layers`) and an
  "Add/Remove programs" entry;
- it adds inbound firewall rules for the game executables with `netsh` (LAN / online play);
- it copies itself to `<install folder>\Coleccion\Coleccion BFME.exe`, which is the launcher;
- for Age of the Ring only, it reads the current mod version from `https://vps.ageofthering.net/launcher-api/version/current`
  to offer an update.

The `d3d9.dll` proxies load the real `d3d9.dll` from `System32` and patch the game's code **in memory only**
(`VirtualProtect` + a few hooks). They check the exact game version first and do nothing if it does not match;
every change is logged to `bfme_fix.log` next to the game.

## Third-party components (not in this repository)

- **SAGE-Unlocked** by TheeHorse, GPL-3.0: https://github.com/TheeHorse/SAGE-Unlocked (60 fps in BFME2 / RotWK / AotR)
- **BFME1 patch 2.22**, **RotWK 2.02** and **Age of the Ring** by their community teams
- **Real-ESRGAN** (BSD-3-Clause) for the texture upscaling

## License

MIT, see `LICENSE`. This license covers only the code in this repository, not the games or their content.
