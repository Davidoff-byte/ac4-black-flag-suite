@echo off
rem Builds the lab plugin AC4BBLab.asi (32-bit, /MT) into build\
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build\obj mkdir build\obj
cl /nologo /O2 /MT /EHa /LD /std:c++17 /W3 /DNDEBUG /D_CRT_SECURE_NO_WARNINGS /Fobuild\obj\ src\aw_main.cpp src\aw_game.cpp src\aw_extras.cpp src\aw_boot.cpp src\aw_pad.cpp src\aw_frame.cpp src\aw_style.cpp src\bb_fc.cpp /Febuild\AC4BBLab.asi /link /NOLOGO user32.lib kernel32.lib || exit /b 1
echo built %~dp0build\AC4BBLab.asi
