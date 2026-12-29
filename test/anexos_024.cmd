@echo off
setlocal
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist out mkdir out
cl /nologo /O2 /MT /W3 /EHsc /std:c++17 /utf-8 /DSH2_024 /DSH2_TESTE_ANEXOS /Foout\anexos_024.obj anexos.cpp /Feout\anexos_024.exe || exit /b 1
out\anexos_024.exe
