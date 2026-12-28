@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist out mkdir out
if "%AC4MAIN_SRC%"=="" (set ST=..\..\src) else (set ST=%AC4MAIN_SRC%)
set IM=%ST%\third_party\imgui
cl /nologo /O2 /MT /EHa /W1 /I%ST%\main /I%IM% test_combat_panel.cpp %IM%\imgui.cpp %IM%\imgui_draw.cpp %IM%\imgui_tables.cpp %IM%\imgui_widgets.cpp /Fo:out\ /Fe:out\test_combat_panel.exe /link user32.lib kernel32.lib >out\build.log 2>&1 || (type out\build.log & exit /b 1)
copy /y ..\..\game\plugins\AC4Combat.ini out\AC4Combat.test.ini >nul
out\test_combat_panel.exe "%CD%\out\AC4Combat.test.ini" "%CD%\out\test.log"
if errorlevel 1 exit /b 1
cl /nologo /O2 /MT /EHa /W1 /I%ST%\main /I%IM% /I%ST%\gfx test_presets.cpp %ST%\main\world_unit.cpp stub_gfx.cpp %IM%\imgui.cpp %IM%\imgui_draw.cpp %IM%\imgui_tables.cpp %IM%\imgui_widgets.cpp /Fo:out\ /Fe:out\test_presets.exe /link user32.lib kernel32.lib >out\build2.log 2>&1 || (type out\build2.log & exit /b 1)
rem presets are tested from the master copies (custom-presets) against the live AC4Combat.ini, in a scratch plugins dir
if exist out\plugins rmdir /s /q out\plugins
mkdir out\plugins\presets\combat
copy /y ..\..\game\plugins\AC4Combat.ini out\plugins\ >nul
copy /y "..\..\custom-presets\gfx\*.ini" out\plugins\presets\ >nul
copy /y "..\..\custom-presets\combat\*.ini" out\plugins\presets\combat\ >nul
out\test_presets.exe "%CD%\out\plugins" "%CD%\out\test_presets.log"
