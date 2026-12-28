@call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul
cl /nologo /EHsc /I "D:\Default Project\projects\assassins-creed\bf-coop\ref\AC4Coop-sail\v2\engine" offs.cpp "D:\Default Project\projects\assassins-creed\bf-coop\ref\AC4Coop-sail\v2\engine\HookMath.cpp" /Fe:offs.exe 2>&1 | findstr /v "^$"
offs.exe
