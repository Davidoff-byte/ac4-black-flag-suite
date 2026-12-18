@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0.."
cl /nologo /O2 /EHsc /W3 /DAC4GFX_TEST tools\test_lighting.cpp src\lighting.cpp /Fo:out\ /Fe:out\test_lighting.exe kernel32.lib >nul || exit /b 1
out\test_lighting.exe
