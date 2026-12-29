@echo off
setlocal
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
cl /nologo /c /O2 /MT /W3 /Fobuild\ src\vt.c src\exports.c || exit /b 1
cl /nologo /c /O2 /MT /W3 /EHsc /std:c++17 /utf-8 /DSH2_024 /D_CRT_SECURE_NO_WARNINGS /Fobuild\ src\sh2patch.cpp || exit /b 1
rc /nologo /c65001 /fo build\version.res src\version.rc || exit /b 1
link /nologo /DLL /OUT:build\version.dll build\vt.obj build\exports.obj build\sh2patch.obj build\version.res d3d12.lib dxgi.lib user32.lib gdi32.lib || exit /b 1
if not exist dist mkdir dist
cd instalador
rc /nologo /fo ..\build\instalador.res instalador.rc || exit /b 1
cl /nologo /O2 /MT /W3 /EHsc /std:c++17 /utf-8 /D_CRT_SECURE_NO_WARNINGS /Fo..\build\ instalador.cpp ..\build\instalador.res /Fe..\dist\SH2Patch-Instalador.exe /link /SUBSYSTEM:WINDOWS /MANIFEST:NO user32.lib shell32.lib ole32.lib advapi32.lib comctl32.lib bcrypt.lib || exit /b 1
