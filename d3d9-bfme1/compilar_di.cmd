@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul 2>nul
cd /d %~dp0
cl /nologo /O2 /MT /LD dinput8_arranque.cpp /Fe:dinput8.dll /link /DEF:dinput8.def user32.lib
