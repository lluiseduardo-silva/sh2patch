@echo off
setlocal
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist out mkdir out
cl /nologo /O2 /MT /EHsc /std:c++17 /utf-8 /Foout\ cubo.cpp /Feout\cubo_test.exe user32.lib || exit /b 1
out\cubo_test.exe
