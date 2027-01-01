cmake_minimum_required(VERSION 3.21)
# Product name: Motiva (built as Motiva.exe below). The source tree folder
# (VideoWallpaper/) and internal C++ class names are intentionally left
# as-is - only the build target/executable and product-facing identity
# were renamed. See CLAUDE.md's "Planned work" section.
project(Motiva LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(NOT WIN32)
    message(FATAL_ERROR "Motiva only builds for Windows (uses Win32 desktop APIs).")
endif()

# windows.h's min/max macros break std::min/std::max under MSVC.
if(MSVC)
    add_compile_definitions(NOMINMAX)
endif()

# Sql: the playlist library (.mtv) uses Qt SQL's bundled SQLite driver
# (qsqlite) - no separate SQLite dependency; windeployqt ships the plugin.
find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGL OpenGLWidgets Multimedia MultimediaWidgets Concurrent Svg Sql Network)

qt_standard_project_setup()

# Implementation files (scripts/src/) and their corresponding headers
# (scripts/include/) are listed separately from the executable entry point
# (scripts/main/main.cpp) - see CLAUDE.md's source-layout notes. Headers
# are listed alongside their .cpp here (as before the move) purely so they
# show up in IDE project trees; they compile via #include, not directly.
set(IMPLEMENTATION_SOURCES
    scripts/src/Theme.cpp
    scripts/src/ThemeCustomization.cpp
    scripts/src/GlUi.cpp
    scripts/src/GlPopups.cpp
    scripts/src/GlWindow.cpp
    scripts/src/GlColor.cpp
    scripts/include/GlColor.h
    scripts/include/GlWindow.h
    scripts/include/GlPopups.h
    scripts/include/GlUi.h
    scripts/src/ThemeEditorDialog.cpp
    scripts/include/ThemeEditorDialog.h
    scripts/include/Theme.h
    scripts/src/MotivaToolTip.cpp
    scripts/include/MotivaToolTip.h
    scripts/src/MainWindow.cpp
    scripts/src/PerfProfile.cpp
    scripts/src/ProfileStore.cpp
    scripts/src/PerfProbe.cpp
    scripts/src/VideoApplyTelemetry.cpp
    scripts/src/ProfileSync.cpp
    scripts/src/BrowserApplyTracker.cpp
    scripts/include/ProfileStore.h
    scripts/include/PerfProbe.h
    scripts/include/VideoApplyTelemetry.h
    scripts/include/ProfileSync.h
    scripts/include/BrowserApplyTracker.h
    scripts/include/MainWindow.h
    scripts/src/SettingsDialog.cpp
    scripts/include/SettingsDialog.h
    scripts/src/BinaryRainWindow.cpp
    scripts/include/BinaryRainWindow.h
    scripts/src/ThemeTransitionOverlay.cpp
    scripts/include/ThemeTransitionOverlay.h
    scripts/src/VideoPlayer.cpp
    scripts/include/VideoPlayer.h
    scripts/src/PreviewSource.cpp
    scripts/include/PreviewSource.h
    scripts/include/DesktopScaling.h
    scripts/src/VdWallpaperSurface.cpp
    scripts/src/VdDesktopChrome.cpp
    scripts/include/VdDesktopChrome.h
    scripts/include/VdDesktopModel.h
    scripts/include/VdWallpaperSurface.h
    scripts/src/VirtualDesktopWindow.cpp
    scripts/include/VirtualDesktopWindow.h
    scripts/src/VirtualDesktopSession.cpp
    scripts/include/VirtualDesktopSession.h
    scripts/src/BinaryRainConfig.cpp
    scripts/include/BinaryRainConfig.h
    scripts/src/BinaryRainEngine.cpp
    scripts/include/BinaryRainEngine.h
    scripts/src/WallpaperWindow.cpp
    scripts/include/WallpaperWindow.h
    scripts/src/D3DWallpaperRenderer.cpp
    scripts/include/D3DWallpaperRenderer.h
    scripts/src/WallpaperManager.cpp
    scripts/include/WallpaperManager.h
    scripts/src/OcclusionMonitor.cpp
    scripts/include/OcclusionMonitor.h
    scripts/include/OcclusionRegion.h
    scripts/src/WindowsDesktopWallpaper.cpp
    scripts/include/WindowsDesktopWallpaper.h
    scripts/src/NotificationManager.cpp
    scripts/include/NotificationManager.h
    scripts/src/SettingsManager.cpp
    scripts/include/SettingsManager.h
    scripts/src/RecoveryState.cpp
    scripts/include/RecoveryState.h
    scripts/include/StartupDiagnostics.h
    scripts/src/InstanceIpc.cpp
    scripts/src/BrowserIntegration.cpp
    scripts/src/WebMediaCache.cpp
    scripts/include/InstanceIpc.h
    scripts/include/WebMediaCache.h
    scripts/include/WebMediaName.h
    scripts/src/WindowsShellIntegration.cpp
    scripts/src/LibraryDatabase.cpp
    scripts/include/LibraryDatabase.h
    scripts/src/PlaylistModel.cpp
    scripts/include/PlaylistModel.h
    scripts/src/PlaylistLibrary.cpp
    scripts/include/PlaylistLibrary.h
    scripts/src/MediaRecovery.cpp
    scripts/include/MediaRecovery.h
    scripts/src/PlaylistRotation.cpp
    scripts/include/PlaylistRotation.h
    scripts/src/PlaylistDialog.cpp
    scripts/include/PlaylistDialog.h
    scripts/src/WallpaperEnhancePrompt.cpp
    scripts/include/WallpaperEnhancePrompt.h
    scripts/src/CleanupManager.cpp
    scripts/include/CleanupManager.h
    scripts/src/CleanupWindow.cpp
    scripts/include/CleanupWindow.h
    scripts/src/CategoryFilterDialog.cpp
    scripts/src/CategoryItemPickerDialog.cpp
    scripts/src/FlowDialog.cpp
    scripts/src/MediaPreview.cpp
    scripts/include/CategoryFilterDialog.h
    scripts/include/CategoryItemPickerDialog.h
    scripts/include/FlowDialog.h
    scripts/include/MediaPreview.h
    scripts/src/LocalBackupProvider.cpp
    scripts/include/LocalBackupProvider.h
    scripts/src/Sha256.cpp
    scripts/include/Sha256.h
    scripts/include/BackupProvider.h
    scripts/src/BackupManager.cpp
    scripts/include/BackupManager.h
    scripts/src/BackupWindow.cpp
    scripts/src/RcloneRunner.cpp
    scripts/src/CloudManager.cpp
    scripts/src/CloudWindow.cpp
    scripts/include/BackupWindow.h
    scripts/include/RcloneRunner.h
    scripts/include/CloudManager.h
    scripts/include/CloudWindow.h
    scripts/include/WindowsShellIntegration.h
)

set(ENTRY_POINT_SOURCES
    scripts/main/main.cpp
)

qt_add_executable(Motiva WIN32 ${ENTRY_POINT_SOURCES} ${IMPLEMENTATION_SOURCES} scripts/resources/app.rc scripts/resources/app.qrc)

target_link_libraries(Motiva PRIVATE
    Qt6::Widgets
    Qt6::OpenGL
    Qt6::OpenGLWidgets
    dwmapi
    Qt6::Multimedia
    Qt6::MultimediaWidgets
    Qt6::Concurrent
    Qt6::Svg
    Qt6::Sql
    Qt6::Network
    Crypt32
    Dwmapi
    Shell32
    User32
    Gdi32
    Advapi32
    d3d11
    dxgi
    bcrypt
    dcomp
    d3dcompiler
    ole32
    Wtsapi32
)

target_include_directories(Motiva PRIVATE scripts/include)

# Optional Rust library (native/), loaded at run time through a C ABI. OFF keeps
# the build free of any Rust requirement. See docs/native-integration-proposal.md.
option(MOTIVA_ENABLE_RUST "Build and load the optional Rust library" OFF)
if(MOTIVA_ENABLE_RUST)
    add_subdirectory(native)
    target_sources(Motiva PRIVATE scripts/src/NativeBridge.cpp scripts/include/NativeBridge.h)
    target_include_directories(Motiva PRIVATE native/include)
    target_compile_definitions(Motiva PRIVATE MOTIVA_ENABLE_RUST)
    add_dependencies(Motiva motiva_native_dll)
endif()

set_target_properties(Motiva PROPERTIES
    WIN32_EXECUTABLE TRUE
)

# Living Workspace (M02): compiled in only when requested. Runtime use is further
# gated by the "workspace/enabled" setting, which defaults to off, so a default build
# makes no shell call. The pure engine has no Win32; only the adapters use COM.
option(MOTIVA_ENABLE_WORKSPACE "Compile the Living Workspace engine and shell adapters" OFF)
if(MOTIVA_ENABLE_WORKSPACE)
    target_sources(Motiva PRIVATE
        scripts/src/workspace/CoordinateEngine.cpp scripts/include/workspace/CoordinateEngine.h
        scripts/include/workspace/Types.h
        scripts/src/workspace/WorkspaceModel.cpp scripts/include/workspace/WorkspaceModel.h
        scripts/src/workspace/WorkspaceStateManager.cpp scripts/include/workspace/WorkspaceStateManager.h
        scripts/src/workspace/LayoutPersistence.cpp scripts/include/workspace/LayoutPersistence.h
        scripts/src/workspace/WorkspaceRecoveryManager.cpp scripts/include/workspace/WorkspaceRecoveryManager.h
        scripts/src/workspace/IdentityResolver.cpp scripts/include/workspace/IdentityResolver.h
        scripts/src/workspace/ShellStateReconciler.cpp scripts/include/workspace/ShellStateReconciler.h
        scripts/include/workspace/ShellPort.h
        scripts/src/workspace/NativeIconPositionController.cpp scripts/include/workspace/NativeIconPositionController.h
        scripts/src/workspace/ExplorerLifecycleMonitor.cpp scripts/include/workspace/ExplorerLifecycleMonitor.h
        scripts/src/workspace/NativeDesktopPort.cpp scripts/include/workspace/NativeDesktopPort.h
        scripts/src/workspace/ShellWorker.cpp scripts/include/workspace/ShellWorker.h
        scripts/src/workspace/PositionRestorer.cpp scripts/include/workspace/PositionRestorer.h
        scripts/include/workspace/WrittenPositionStore.h
        # M05-T04 ambient wiring (default-off at runtime, see SettingsManager::workspaceAmbientEnabled)
        scripts/src/workspace/ambient/AmbientSceneEngine.cpp scripts/include/workspace/ambient/AmbientSceneEngine.h
        scripts/src/workspace/ambient/WorkspaceVisualCoordinator.cpp scripts/include/workspace/ambient/WorkspaceVisualCoordinator.h
        scripts/include/workspace/ambient/IAmbientSceneSink.h scripts/include/workspace/ambient/NullAmbientSceneSink.h
        scripts/src/workspace/organization/SpatialRegionManager.cpp scripts/include/workspace/organization/SpatialRegionManager.h
        scripts/src/workspace/viewport/MonitorViewportManager.cpp scripts/include/workspace/viewport/MonitorViewportManager.h
        scripts/src/workspace/viewport/ViewportCamera.cpp scripts/include/workspace/viewport/ViewportCamera.h
        scripts/src/workspace/viewport/MonitorTopologyManager.cpp scripts/include/workspace/viewport/MonitorTopologyManager.h)
    target_compile_definitions(Motiva PRIVATE MOTIVA_ENABLE_WORKSPACE)
endif()

# Per-monitor DPI awareness declared via manifest so physical-pixel window
# placement on multiple monitors with different scale factors is correct.
if(MSVC)
    target_link_options(Motiva PRIVATE "/MANIFESTUAC:level='asInvoker' uiAccess='false'")
    target_sources(Motiva PRIVATE scripts/resources/app.manifest)
endif()

# --- Explorer helper DLL (v2.1: folder "Motiva" menu only for folders that
# contain images). Qt-free COM server implementing IExplorerCommandState; built
# with the normal build, shipped beside Motiva.exe (resources/bin/).
add_library(MotivaShell SHARED scripts/shell/MotivaShell.cpp)
target_link_libraries(MotivaShell PRIVATE ole32 shell32 uuid)
if(MINGW)
    target_link_options(MotivaShell PRIVATE -static -static-libgcc -static-libstdc++)
endif()
set_target_properties(MotivaShell PROPERTIES PREFIX "")
add_dependencies(Motiva MotivaShell)

# --- Browser extension helper (Chrome/Edge/Brave Native Messaging host). Qt-free
# relay between the browser and the running Motiva window; ships beside Motiva.exe.
add_executable(MotivaBrowserHost scripts/browser/MotivaBrowserHost.cpp)
target_link_libraries(MotivaBrowserHost PRIVATE user32)
if(MINGW)
    target_link_options(MotivaBrowserHost PRIVATE -static -static-libgcc -static-libstdc++)
endif()
add_dependencies(Motiva MotivaBrowserHost)

# --- rclone (MIT) powers cloud storage. Dev runs find it in <build>/rclone/;
# scripts/deploy/Deploy.ps1 ships it (with its licence) in resources/bin/rclone/.
# The 85 MB rclone.exe is not kept in git - see third_party/rclone/README.txt.
if(EXISTS "${CMAKE_SOURCE_DIR}/third_party/rclone/rclone.exe")
    add_custom_command(TARGET Motiva POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/third_party/rclone" "$<TARGET_FILE_DIR:Motiva>/rclone"
        VERBATIM)
else()
    message(WARNING "third_party/rclone/rclone.exe is missing - cloud storage will report that rclone was not found.")
endif()

# --- Deployment-root launcher (see the "Organize Final Deployment
# Output" task / scripts/deploy/Deploy.ps1) ---
# A tiny, Qt-free native executable - EXCLUDE_FROM_ALL so a plain
# `cmake --build build` (the normal dev inner loop) never builds it and
# the dev workflow is completely unaffected; it's only built as part of
# the opt-in `deploy` target below, or by name
# (`cmake --build out/build --target MotivaLauncher`). Deliberately kept as
# "MotivaLauncher.exe" inside the build tree itself (never named
# "Motiva.exe" there) so it can never collide with the real Motiva.exe
# output in the same directory - scripts/deploy/Deploy.ps1 renames it to
# "Motiva.exe" only once it copies it out to the deployment root.
add_executable(MotivaLauncher WIN32 EXCLUDE_FROM_ALL scripts/main/launcher.cpp)
target_link_libraries(MotivaLauncher PRIVATE Shell32 User32)
if(MINGW)
    # Must be static: this is the one exe users double-click at the deployment
    # root, and PATH only gets resources\Qt (which holds the MinGW runtime DLLs)
    # once this process itself is running. A dynamic libgcc/libstdc++ import
    # made it fail with 0xC0000135 (DLL not found) before main() ran.
    target_link_options(MotivaLauncher PRIVATE -static -static-libgcc -static-libstdc++)
    # MinGW's default CRT startup expects an ANSI WinMain unless told
    # otherwise - -municode switches it to the wWinMainCRTStartup entry
    # point that matches launcher.cpp's wWinMain(...).
    target_compile_options(MotivaLauncher PRIVATE -municode)
    target_link_options(MotivaLauncher PRIVATE -municode)
endif()

# The launcher, browser host and Explorer DLL must start without the VC++ runtime on PATH
# (the MSVC counterpart of the MinGW static linking above).
if(MSVC)
    set_target_properties(MotivaShell MotivaBrowserHost MotivaLauncher PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# `cmake --build out/build --target deploy` assembles the clean deployment
# directory described in that task: builds both executables, then hands
# off to scripts/deploy/Deploy.ps1 to stage windeployqt's output and reorganize
# it into <repo>/out/deployment/{Motiva.exe, resources/{bin,Qt,plugins}} -
# see that script for the full reasoning (also runnable directly without
# CMake at all, e.g. from a scripted CI/release pipeline).
get_target_property(_qt_qmake_executable Qt6::qmake IMPORTED_LOCATION)
get_filename_component(_qt_bin_dir "${_qt_qmake_executable}" DIRECTORY)
add_custom_target(deploy
    # Must stay first: a non-zero exit stops the target before anything is changed.
    COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File
            "${CMAKE_SOURCE_DIR}/scripts/deploy/AssertNotRunning.ps1"
    COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File
            "${CMAKE_SOURCE_DIR}/scripts/deploy/Deploy.ps1"
            -BuildDir "${CMAKE_BINARY_DIR}"
            -QtBinDir "${_qt_bin_dir}"
            -OutDir "${CMAKE_SOURCE_DIR}/out/deployment"
    DEPENDS Motiva MotivaLauncher
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Assembling clean deployment directory in out/deployment/ (see scripts/deploy/Deploy.ps1)"
    VERBATIM
)
