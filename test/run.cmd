@echo off
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist out mkdir out
cl /nologo /O2 /MT /EHsc /std:c++17 /D_CRT_SECURE_NO_WARNINGS /Foout\ app.cpp /Feout\sh2patch_test.exe /link d3d12.lib dxgi.lib user32.lib || exit /b 1
copy /y ..\build\version.dll out\ >nul
cd out
if not exist sh2patch mkdir sh2patch
(echo [SH2Patch]& echo ReciclarUpload=%1& echo ReciclarHeaps=%1& echo OciosoUploadMB=%2& echo OciosoHeapsMB=%2& echo DRED=1)>sh2patch\sh2patch.ini
.\sh2patch_test.exe
