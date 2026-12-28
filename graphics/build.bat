@echo off
rem Builds AC4Gfx.asi (x86) and deploys it to the GRAPHICS install only (D:\AC4-GFX\game\plugins).
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist out mkdir out
cl /nologo /O2 /MT /EHa /W3 /LD /DNDEBUG /Ithird_party\imgui src\ac4gfx.cpp src\shaders.cpp src\lighting.cpp src\sunlight.cpp src\clouds.cpp src\overlay.cpp third_party\imgui\imgui.cpp third_party\imgui\imgui_draw.cpp third_party\imgui\imgui_tables.cpp third_party\imgui\imgui_widgets.cpp third_party\imgui\backends\imgui_impl_dx11.cpp /Fo:out\ /Fe:out\AC4Gfx.asi /link user32.lib kernel32.lib d3dcompiler.lib dxguid.lib || exit /b 1
if "%1"=="nodeploy" exit /b 0
set DST=D:\AC4-GFX\game\plugins
if not exist "%DST%" mkdir "%DST%"
copy /y out\AC4Gfx.asi "%DST%\" >nul || exit /b 1
if not exist "%DST%\AC4Gfx.ini" copy /y src\AC4Gfx.ini "%DST%\" >nul
if not exist "%DST%\shaders" mkdir "%DST%\shaders"
copy /y src\shaders\*.hlsl "%DST%\shaders\" >nul
if not exist "%DST%\presets" mkdir "%DST%\presets"
for %%f in (src\presets\*.ini) do if not exist "%DST%\presets\%%~nxf" copy "%%f" "%DST%\presets\" >nul
echo deployed to %DST%
