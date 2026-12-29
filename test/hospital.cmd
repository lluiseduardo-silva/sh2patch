@echo off
setlocal
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist out mkdir out
cl /nologo /O2 /MT /W3 /EHsc /std:c++17 /utf-8 /Foout\ hospital.cpp /Feout\hospital_test.exe || exit /b 1
out\hospital_test.exe
