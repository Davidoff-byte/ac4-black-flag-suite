@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul 2>&1
cd /d "%~dp0.."
if not exist out\s mkdir out\s
cl /nologo /O2 /EHsc tools\test_sunlight.cpp src\sunlight.cpp /Fo:out\s\ /Fe:out\test_sunlight.exe /link user32.lib || exit /b 1
