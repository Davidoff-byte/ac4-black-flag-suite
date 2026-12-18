@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0.."
if not exist out mkdir out
cl /nologo /O2 /EHsc /W3 tools\oracle_composite.cpp /Fo:out\ /Fe:out\oracle_composite.exe || exit /b 1
out\oracle_composite.exe "D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe" src\shaders\composite.hlsl
