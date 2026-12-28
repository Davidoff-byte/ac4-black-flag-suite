@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0.."
if not exist out\c mkdir out\c
cl /nologo /O2 /EHsc /W3 tools\test_matpatch.cpp /Fo:out\c\ /Fe:out\test_matpatch.exe || exit /b 1
