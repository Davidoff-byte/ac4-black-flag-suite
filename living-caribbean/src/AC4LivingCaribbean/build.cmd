@echo off
setlocal EnableExtensions
rem Build the AC4LivingCaribbean Phase 1 probe plugin (x86, MSVC v143, DynamicLibrary -> .asi).
rem Output: <project>\build\AC4LivingCaribbean.asi  (project-local only; never the game dir)
rem Usage:  src\AC4LivingCaribbean\build.cmd [Release|Debug]     (default Release)
rem Does NOT install, launch or touch the game. Static build only.

set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"
if /I not "%CONFIG%"=="Release" if /I not "%CONFIG%"=="Debug" (
  echo [build] unknown configuration "%CONFIG%" ^(expected Debug or Release^)
  exit /b 2
)

set "SRCDIR=%~dp0"
for %%I in ("%SRCDIR%..\..") do set "PROJ=%%~fI"
set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat"
if not exist "%VCVARS%" (
  echo [build] vcvarsall.bat not found: "%VCVARS%"
  exit /b 1
)

call "%VCVARS%" x86 >nul
if errorlevel 1 (
  echo [build] vcvarsall.bat x86 failed
  exit /b 1
)

echo [build] project: %PROJ%
echo [build] config : %CONFIG% ^| platform Win32 ^| toolset v143
echo [build] cl     :
where cl
cl 2>&1 | findstr /C:"Version"
echo [build] msbuild:
msbuild -version -nologo

msbuild "%SRCDIR%AC4LivingCaribbean.vcxproj" /nologo /t:Rebuild /p:Configuration=%CONFIG% /p:Platform=Win32 /p:PlatformToolset=v143 /m:1 /nr:false /v:minimal
if errorlevel 1 (
  echo [build] MSBUILD FAILED
  exit /b 1
)

set "OUT=%PROJ%\build\AC4LivingCaribbean.asi"
if not exist "%OUT%" (
  echo [build] FAILED: expected output missing: "%OUT%"
  exit /b 1
)

echo [build] OK: "%OUT%"
for %%F in ("%OUT%") do echo [build] size: %%~zF bytes
certutil -hashfile "%OUT%" SHA256 | findstr /V /C:"hash" /C:"CertUtil"
exit /b 0
