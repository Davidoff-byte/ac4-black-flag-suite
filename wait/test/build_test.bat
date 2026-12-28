@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul
cd /d "%~dp0"
cl /nologo /std:c++20 /EHsc /O2 /W3 test_core.cpp /Fe:test_core.exe && .\test_core.exe
