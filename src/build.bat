@echo off
rem Builds out\SotfVisual.exe, with the mod DLL inside it. Needs Visual Studio with the C++ workload.
setlocal
cd /d "%~dp0"
set VC=
for %%P in ("C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools" "C:\Program Files\Microsoft Visual Studio\18\Community") do if exist "%%~P\VC\Auxiliary\Build\vcvars64.bat" set VC=%%~P
call "%VC%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
if not exist out mkdir out
fxc /nologo /O3 /T vs_4_0 /E vs /Vn g_vs /Fh out\overlay_vs.h overlay.hlsl >nul || exit /b 1
fxc /nologo /O3 /T ps_4_0 /E ps /Vn g_ps /Fh out\overlay_ps.h overlay.hlsl >nul || exit /b 1
set F=/nologo /utf-8 /O2 /MT /std:c++17 /EHa /W3 /DUNICODE /D_CRT_SECURE_NO_WARNINGS /Foout\
set L=user32.lib gdi32.lib gdiplus.lib dwmapi.lib ole32.lib advapi32.lib shell32.lib
rc /nologo /DMENU /fo out\menu.res assets.rc >nul || exit /b 1
cl %F% /LD main.cpp engine.cpp visuals.cpp overlay.cpp menu.cpp configs.cpp boost.cpp tune.cpp /Feout\SotfVisual.dll out\menu.res /link %L% || exit /b 1
rc /nologo /fo out\launcher.res assets.rc >nul || exit /b 1
cl %F% launcher.cpp /Feout\SotfVisual.exe out\launcher.res /link /SUBSYSTEM:WINDOWS %L% || exit /b 1
if not "%1"=="test" exit /b 0
cl %F% /DMENU_TEST test.cpp visuals.cpp overlay.cpp menu.cpp configs.cpp boost.cpp tune.cpp /Feout\test.exe out\menu.res /link %L% || exit /b 1
cl %F% /DLAUNCHER_TEST launcher.cpp /Feout\launcher_test.exe out\launcher.res /link /SUBSYSTEM:WINDOWS %L% || exit /b 1
