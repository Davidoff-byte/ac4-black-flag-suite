@echo off
setlocal
cd /d "%~dp0"
if exist selftest_features_tmp rmdir /s /q selftest_features_tmp
selftest_features.exe
exit /b %errorlevel%
