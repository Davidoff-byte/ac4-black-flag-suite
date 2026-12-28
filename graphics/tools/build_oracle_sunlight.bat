@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0.."
cl /nologo /O2 /EHsc /W3 tools\oracle_sunlight.cpp /Fo:out\ /Fe:out\oracle_sunlight.exe || exit /b 1
