@echo off
rem Builds Motiva, rebuilds out\deployment via the CMake deploy target (closes a running Motiva first) and launches it.
rem Auto-detects the newest installed Qt (mingw_64 kit) and MinGW under QT_ROOT, and reconfigures out\build
rem when its cached compiler/Qt no longer matches (e.g. after a Qt upgrade).
setlocal enabledelayedexpansion
rem Qt root: the folder that holds Tools\ and the version folders. Override by setting QT_ROOT before running.
if not defined QT_ROOT set "QT_ROOT=D:\Library\Qt6"

set "QT_KIT="
for /f "delims=" %%D in ('dir /b /ad /o:n "%QT_ROOT%\6.*" 2^>nul') do (
    if exist "%QT_ROOT%\%%D\mingw_64\bin\qmake.exe" set "QT_KIT=%QT_ROOT%\%%D\mingw_64"
)
set "MINGW="
for /f "delims=" %%D in ('dir /b /ad /o:n "%QT_ROOT%\Tools\mingw*_64" 2^>nul') do (
    if exist "%QT_ROOT%\Tools\%%D\bin\g++.exe" set "MINGW=%QT_ROOT%\Tools\%%D"
)
if not defined QT_KIT (
    echo No Qt mingw_64 kit found under %QT_ROOT%. Set QT_ROOT to the folder containing Tools and the Qt version folders.
    exit /b 1
)
if not defined MINGW (
    echo No MinGW toolchain found under %QT_ROOT%\Tools.
    exit /b 1
)
echo Using Qt: %QT_KIT%
echo Using MinGW: %MINGW%

set "PATH=%MINGW%\bin;%QT_ROOT%\Tools\CMake_64\bin;%QT_ROOT%\Tools\Ninja;%QT_KIT%\bin;%PATH%"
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
set "GPP_FWD=%MINGW:\=/%/bin/g++.exe"
if not exist out\build\CMakeCache.txt set "NEED_CONFIG=1"
if not defined NEED_CONFIG (
    findstr /I /L /C:"CMAKE_CXX_COMPILER:STRING=!GPP_FWD!" out\build\CMakeCache.txt >nul || set "NEED_CONFIG=1"
    findstr /I /L /C:"Qt6_DIR:PATH=!KIT_FWD!/" out\build\CMakeCache.txt >nul || set "NEED_CONFIG=1"
)
if defined NEED_CONFIG (
    echo Configuring out\build ...
    if exist out\build\CMakeCache.txt del /q out\build\CMakeCache.txt
    if exist out\build\CMakeFiles rmdir /s /q out\build\CMakeFiles
    cmake -S . -B out\build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=!KIT_FWD!" "-DCMAKE_CXX_COMPILER=!GPP_FWD!" "-DCMAKE_C_COMPILER=%MINGW:\=/%/bin/gcc.exe" || exit /b 1
)

rem The deploy target rebuilds out\deployment from scratch with this Qt's windeployqt, so the Qt DLLs and
rem plugins (e.g. sqldrivers\qsqlite.dll) always match the exe. Copying only Motiva.exe left stale plugins
rem after a Qt upgrade and broke the SQLite driver.
cmake --build out\build --target deploy || exit /b 1
echo Built and deployed.
start "" "out\deployment\Motiva.exe"
