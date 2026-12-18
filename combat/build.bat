@echo off
rem Builds AC4Combat.asi (x86) and deploys it to the COMBAT install only (D:\AC4-COMBAT\game\plugins).
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist out mkdir out
cl /nologo /O2 /MT /EHa /W3 /LD src\ac4combat.cpp /Fo:out\ /Fe:out\AC4Combat.asi /link user32.lib kernel32.lib || exit /b 1
if "%1"=="nodeploy" exit /b 0
set DST=D:\AC4-COMBAT\game\plugins
if not exist "%DST%" mkdir "%DST%"
copy /y out\AC4Combat.asi "%DST%\" >nul || exit /b 1
if not exist "%DST%\AC4Combat.ini" copy /y src\AC4Combat.ini "%DST%\" >nul
echo deployed to %DST%
