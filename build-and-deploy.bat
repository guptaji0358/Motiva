@echo off
rem Builds Motiva with MSVC, rebuilds out\deployment via the CMake deploy target (closes a running Motiva first) and launches it.
rem Uses the newest Qt msvc*_64 kit under QT_ROOT and the Visual Studio C++ tools (with their CMake and Ninja), and
rem reconfigures out\build when its cached compiler/Qt no longer matches.
setlocal enabledelayedexpansion
rem Qt root: the folder that holds the version folders. Override by setting QT_ROOT before running.
if not defined QT_ROOT set "QT_ROOT=E:\Tools\Frameworks\Qt"

set "QT_KIT="
for /f "delims=" %%D in ('dir /b /ad /o:n "%QT_ROOT%\6.*" 2^>nul') do (
    for /f "delims=" %%K in ('dir /b /ad /o:n "%QT_ROOT%\%%D\msvc*_64" 2^>nul') do (
        if exist "%QT_ROOT%\%%D\%%K\bin\qmake.exe" set "QT_KIT=%QT_ROOT%\%%D\%%K"
    )
)
if not defined QT_KIT (
    echo No Qt MSVC kit found under %QT_ROOT%. Set QT_ROOT to the folder containing the Qt version folders.
    exit /b 1
)
if not exist "%QT_KIT%\lib\cmake\Qt6Multimedia" (
    echo The Qt kit %QT_KIT% has no Qt Multimedia module. Add it with the Qt Maintenance Tool.
    exit /b 1
)

set "VSDIR="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%I"
if not defined VSDIR (
    echo Visual Studio with the C++ x64 tools was not found.
    exit /b 1
)
echo Using Qt: %QT_KIT%
echo Using Visual Studio: !VSDIR!
call "!VSDIR!\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1

set "VSCMAKE=!VSDIR!\Common7\IDE\CommonExtensions\Microsoft\CMake"
set "PATH=!VSCMAKE!\CMake\bin;!VSCMAKE!\Ninja;%QT_KIT%\bin;!PATH!"
set "CC=cl"
set "CXX=cl"
cd /d "%~dp0"
taskkill /F /IM Motiva.exe >nul 2>&1
rem MotivaBrowserHost.exe (native messaging host started by the browser) locks files in out\deployment and makes the deploy fail.
taskkill /F /IM MotivaBrowserHost.exe >nul 2>&1

rem Explorer loads MotivaShell.dll (right-click menu) from out\deployment and keeps it locked, which makes the
rem deploy target fail while wiping that folder. If the DLL is locked, restart Explorer to release it.
set "SHELL_DLL=out\deployment\resources\bin\MotivaShell.dll"
if exist "%SHELL_DLL%" (
    (>>"%SHELL_DLL%" (call )) 2>nul || (
        echo MotivaShell.dll is locked by Explorer - restarting Explorer to release it...
        taskkill /F /IM explorer.exe >nul 2>&1
        timeout /t 2 /nobreak >nul
        start "" explorer.exe
        timeout /t 2 /nobreak >nul
    )
)

rem Reconfigure when the build dir is missing or was configured with a different compiler / Qt.
set "NEED_CONFIG="
set "KIT_FWD=%QT_KIT:\=/%"
if not exist out\build\CMakeCache.txt set "NEED_CONFIG=1"
if not defined NEED_CONFIG (
    findstr /I /R /C:"^CMAKE_CXX_COMPILER:.*cl\.exe" out\build\CMakeCache.txt >nul || set "NEED_CONFIG=1"
    findstr /I /L /C:"Qt6_DIR:PATH=!KIT_FWD!/" out\build\CMakeCache.txt >nul || set "NEED_CONFIG=1"
)
if defined NEED_CONFIG (
    echo Configuring out\build ...
    if exist out\build\CMakeCache.txt del /q out\build\CMakeCache.txt
    if exist out\build\CMakeFiles rmdir /s /q out\build\CMakeFiles
    cmake -S . -B out\build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=!KIT_FWD!" || exit /b 1
)

rem The deploy target rebuilds out\deployment from scratch with this Qt's windeployqt, so the Qt DLLs and
rem plugins (e.g. sqldrivers\qsqlite.dll) always match the exe. Copying only Motiva.exe left stale plugins
rem after a Qt upgrade and broke the SQLite driver.
cmake --build out\build --target deploy || exit /b 1
echo Built and deployed.
start "" "out\deployment\Motiva.exe"
