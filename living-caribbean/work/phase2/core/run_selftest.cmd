@echo off
setlocal
cd /d "%~dp0"
selftest.exe
exit /b %errorlevel%
