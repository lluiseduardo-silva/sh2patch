@echo off
rem Uso: test\menu.cmd [frente^|fs]   Sem argumento nao toma o foco; com ele, nao use o PC por ~10 s.
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist out-menu\sh2patch mkdir out-menu\sh2patch
cl /nologo /O2 /MT /EHsc /std:c++17 /D_CRT_SECURE_NO_WARNINGS /Foout-menu\ menu.cpp /Feout-menu\sh2patch_test.exe /link d3d12.lib dxgi.lib user32.lib gdi32.lib version.lib || exit /b 1
copy /y ..\build\version.dll out-menu\ >nul
cd out-menu
del /q sh2patch\menu.ini 2>nul
(echo [SH2Patch]& echo ReciclarUpload=1& echo ReciclarHeaps=1& echo Registro=0)>sh2patch\sh2patch.ini
.\sh2patch_test.exe %1
