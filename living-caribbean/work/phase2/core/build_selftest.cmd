@echo off
setlocal
set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat"
call "%VCVARS%" x86 >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
cl /nologo /EHa /W3 selftest_main.cpp /Fe:selftest.exe bcrypt.lib user32.lib
exit /b %errorlevel%
