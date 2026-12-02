@echo off
setlocal
rem   build.bat       -> demo.exe      (size-optimised release, target < 64 KB)
rem   build.bat dev   -> demo_dev.exe  (adds --shot / --wav / --test tooling)

where cl >nul 2>nul
if not errorlevel 1 goto have_cl

set "PF86=%ProgramFiles(x86)%"
set "VCVARS="
for %%E in (BuildTools Community Professional Enterprise) do (
    for %%Y in (2022 2019 18) do (
        if exist "%PF86%\Microsoft Visual Studio\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat" if not defined VCVARS set "VCVARS=%PF86%\Microsoft Visual Studio\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat"
        if exist "%ProgramFiles%\Microsoft Visual Studio\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat" if not defined VCVARS set "VCVARS=%ProgramFiles%\Microsoft Visual Studio\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat"
    )
)
if not defined VCVARS (
    echo Could not find vcvars64.bat. Run this from a Developer Command Prompt.
    exit /b 1
)
call "%VCVARS%" >nul 2>nul

:have_cl
cd /d "%~dp0"
if not exist build mkdir build

set OUT=demo.exe
set DEFS=
if /i "%1"=="dev" (
    set OUT=demo_dev.exe
    set DEFS=/DDEV
)

rem /MD uses the Windows 10+ universal CRT (already part of the OS) instead of linking it in;
rem libvcruntime.lib links the small VC runtime statically so no redistributable is needed.
cl /nologo /Os /GS- /Gy /GL /fp:fast /MD %DEFS% /Fo:build\ /Fe:%OUT% main.c ^
   /link /SUBSYSTEM:WINDOWS /OPT:REF,ICF /LTCG /MERGE:.rdata=.text /FIXED /DYNAMICBASE:NO /EMITTOOLVERSIONINFO:NO /NODEFAULTLIB:vcruntime.lib libvcruntime.lib ^
   kernel32.lib user32.lib gdi32.lib opengl32.lib winmm.lib
if errorlevel 1 exit /b 1

for %%F in (%OUT%) do echo.& echo Built %OUT%: %%~zF bytes

