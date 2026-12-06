cmake_minimum_required(VERSION 3.21)
project(MotivaBenchHost LANGUAGES CXX)

# Opt-in benchmark host (not part of the Motiva build or deployment). Compiles
# the production sources unchanged; see ../run_benchmarks.py.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia Concurrent Network)

set(S ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
set(I ${CMAKE_CURRENT_SOURCE_DIR}/../../include)

qt_add_executable(MotivaBenchHost
    bench_host.cpp
    ${S}/WallpaperManager.cpp ${I}/WallpaperManager.h
    ${S}/WallpaperWindow.cpp ${I}/WallpaperWindow.h
    ${S}/D3DWallpaperRenderer.cpp ${I}/D3DWallpaperRenderer.h
    ${S}/VideoPlayer.cpp ${I}/VideoPlayer.h
    ${S}/OcclusionMonitor.cpp ${I}/OcclusionMonitor.h
    ${S}/WindowsDesktopWallpaper.cpp ${I}/WindowsDesktopWallpaper.h
    ${S}/BinaryRainConfig.cpp ${S}/BinaryRainEngine.cpp
    ${S}/RecoveryState.cpp ${I}/RecoveryState.h
    ${S}/VideoApplyTelemetry.cpp ${I}/VideoApplyTelemetry.h
    ${S}/PerfProbe.cpp ${I}/PerfProbe.h
    ${S}/ProfileStore.cpp ${I}/ProfileStore.h
    ${S}/PerfProfile.cpp)
target_include_directories(MotivaBenchHost PRIVATE ${I})
target_link_libraries(MotivaBenchHost PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Multimedia Qt6::Concurrent
    Qt6::Network dwmapi d3d11 dxgi dcomp d3dcompiler bcrypt ole32 shell32 uuid user32 gdi32 advapi32 Wtsapi32)
