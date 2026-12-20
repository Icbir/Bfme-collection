@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul
cd /d %~dp0
cl /nologo /O2 /MT /EHsc /LD d3d9proxy.cpp /Fe:d3d9.dll /link /DEF:d3d9.def user32.lib winmm.lib > compilar.log 2>&1
type compilar.log
