@echo off
rem Builds AC4Outfits.asi (x86) into asi\out.
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul
cd /d "%~dp0"
if not exist out mkdir out
cl /nologo /O2 /MT /EHsc /W3 /LD ac4outfits.cpp /Fo:out\ /Fe:out\AC4Outfits.asi /link user32.lib kernel32.lib || exit /b 1
