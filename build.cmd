@echo off
setlocal
set "OUTPUT=%~1"
if not defined OUTPUT set "OUTPUT=%~dp0dist"
for %%I in ("%OUTPUT%") do set "OUTPUT=%%~fI"

if not "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    echo Run build.cmd from the x64 Native Tools Command Prompt for Visual Studio.
    exit /b 1
)
if not exist "%OUTPUT%\mods" mkdir "%OUTPUT%\mods" || exit /b 1
if not exist "%OUTPUT%\plugins" mkdir "%OUTPUT%\plugins" || exit /b 1
if not exist "%OUTPUT%\obj" mkdir "%OUTPUT%\obj" || exit /b 1

set "FLAGS=/nologo /std:c++20 /utf-8 /O2 /MT /EHsc /W4 /WX /guard:cf /DWIN32_LEAN_AND_MEAN /DNOMINMAX"
pushd "%~dp0"
cl %FLAGS% /LD /Fo"%OUTPUT%\obj\\" src\bridge.cpp ^
    /link /INCREMENTAL:NO /GUARD:CF /OUT:"%OUTPUT%\mods\VodkaDiscordRPC.dll" /IMPLIB:"%OUTPUT%\obj\VodkaDiscordRPC.lib"
if errorlevel 1 goto failed
cl %FLAGS% /Ivendor /Fo"%OUTPUT%\obj\\" src\presence.cpp src\discord_pipe.cpp ^
    /link /INCREMENTAL:NO /GUARD:CF /SUBSYSTEM:WINDOWS /OUT:"%OUTPUT%\mods\VodkaDiscordRPC.exe"
if errorlevel 1 goto failed
cl %FLAGS% /LD /Ivendor /Fo"%OUTPUT%\obj\\" src\vise_plugin.cpp ^
    /link /INCREMENTAL:NO /GUARD:CF /OUT:"%OUTPUT%\plugins\VodkaDiscordGameplay.asi" /IMPLIB:"%OUTPUT%\obj\VodkaDiscordGameplay.lib"
if errorlevel 1 goto failed
popd
exit /b 0

:failed
popd
exit /b 1
