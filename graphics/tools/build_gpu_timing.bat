@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0.."
cl /nologo /O2 /EHsc /W3 tools\oracle_sunlight.cpp /DSLW=1920 /DSLH=1080 /Fo:out\s\ /Fe:out\oracle_gpu.exe || exit /b 1
