cmake_minimum_required(VERSION 3.21)
project(MotivaTests LANGUAGES CXX)

# Standalone, opt-in unit tests (not part of the Motiva build). They compile
# only the Qt-light Binary Rain model and engine, so they need Qt Core/Gui/Test
# and no Multimedia, D3D or Win32 desktop code.
#   cmake -S scripts/tests -B <dir> -G Ninja -DCMAKE_PREFIX_PATH=<Qt kit>
#   cmake --build <dir> && <dir>/BinaryRainTests
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
# Same as the root CMakeLists: windows.h's min/max macros break std::min/std::max under MSVC.
if(MSVC)
    add_compile_definitions(NOMINMAX)
endif()
find_package(Qt6 REQUIRED COMPONENTS Core Gui Test)

qt_add_executable(BinaryRainTests
    BinaryRainTests.cpp
    ../src/BinaryRainConfig.cpp
    ../src/BinaryRainEngine.cpp)
target_include_directories(BinaryRainTests PRIVATE ../include)
target_link_libraries(BinaryRainTests PRIVATE Qt6::Core Qt6::Gui Qt6::Test)

qt_add_executable(WebMediaNameTests WebMediaNameTests.cpp)
target_include_directories(WebMediaNameTests PRIVATE ../include)
target_link_libraries(WebMediaNameTests PRIVATE Qt6::Core Qt6::Test)

qt_add_executable(DesktopScalingTests DesktopScalingTests.cpp)
target_include_directories(DesktopScalingTests PRIVATE ../include)
target_link_libraries(DesktopScalingTests PRIVATE Qt6::Core Qt6::Test)

qt_add_executable(VdDesktopTests VdDesktopTests.cpp)
target_include_directories(VdDesktopTests PRIVATE ../include)
target_link_libraries(VdDesktopTests PRIVATE Qt6::Core Qt6::Test)

# VideoPlayer lifecycle test: needs Qt Multimedia and the D3D libs (VideoPlayer
# links D3DWallpaperRenderer::tagAsStill). Skipped when Multimedia is absent.
find_package(Qt6 QUIET COMPONENTS Widgets Multimedia Concurrent)
if(TARGET Qt6::Multimedia AND TARGET Qt6::Widgets AND TARGET Qt6::Concurrent)
    qt_add_executable(VideoPlayerRainTests
        VideoPlayerRainTests.cpp
        ../src/BinaryRainConfig.cpp
        ../src/BinaryRainEngine.cpp
        ../src/VideoPlayer.cpp
        ../src/D3DWallpaperRenderer.cpp
        ../include/VideoPlayer.h
        ../include/D3DWallpaperRenderer.h)
    target_include_directories(VideoPlayerRainTests PRIVATE ../include)
    target_link_libraries(VideoPlayerRainTests PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Test
        Qt6::Multimedia Qt6::Concurrent d3d11 dxgi dcomp d3dcompiler ole32 User32 Gdi32 Dwmapi)
endif()

# GUI regression test for the Virtual Desktop flicker fixes (in-place F11 restyle,
# covering-rect window, first-frame signal). Needs a real desktop + OpenGL; the
# test skips itself otherwise. Links the same sources the Motiva target uses.
find_package(Qt6 QUIET COMPONENTS OpenGL OpenGLWidgets Svg Sql Network)
if(TARGET Qt6::OpenGLWidgets AND TARGET Qt6::Multimedia AND TARGET Qt6::Widgets AND TARGET Qt6::Concurrent
   AND TARGET Qt6::Svg AND TARGET Qt6::Sql AND TARGET Qt6::Network)
    set(MOTIVA_SRC ../src)
    set(MOTIVA_INC ../include)
    qt_add_executable(VdWindowTests
        VdWindowTests.cpp
        ${MOTIVA_SRC}/VirtualDesktopWindow.cpp ${MOTIVA_INC}/VirtualDesktopWindow.h
        ${MOTIVA_SRC}/VdWallpaperSurface.cpp ${MOTIVA_INC}/VdWallpaperSurface.h
        ${MOTIVA_SRC}/VdDesktopChrome.cpp ${MOTIVA_INC}/VdDesktopChrome.h
        ${MOTIVA_SRC}/GlUi.cpp ${MOTIVA_INC}/GlUi.h
        ${MOTIVA_SRC}/GlWindow.cpp ${MOTIVA_INC}/GlWindow.h
        ${MOTIVA_SRC}/GlPopups.cpp ${MOTIVA_INC}/GlPopups.h
        ${MOTIVA_SRC}/GlColor.cpp ${MOTIVA_INC}/GlColor.h
        ${MOTIVA_SRC}/Theme.cpp ${MOTIVA_INC}/Theme.h
        ${MOTIVA_SRC}/ThemeCustomization.cpp
        ${MOTIVA_SRC}/PreviewSource.cpp ${MOTIVA_INC}/PreviewSource.h
        ${MOTIVA_SRC}/VideoPlayer.cpp ${MOTIVA_INC}/VideoPlayer.h
        ${MOTIVA_SRC}/D3DWallpaperRenderer.cpp ${MOTIVA_INC}/D3DWallpaperRenderer.h
        ${MOTIVA_SRC}/BinaryRainConfig.cpp ${MOTIVA_INC}/BinaryRainConfig.h
        ${MOTIVA_SRC}/BinaryRainEngine.cpp ${MOTIVA_INC}/BinaryRainEngine.h)
    target_include_directories(VdWindowTests PRIVATE ${MOTIVA_INC})
    target_link_libraries(VdWindowTests PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets
        Qt6::Multimedia Qt6::Concurrent Qt6::Svg Qt6::Sql Qt6::Network Qt6::Test
        d3d11 dxgi dcomp d3dcompiler ole32 User32 Gdi32 Dwmapi)
endif()

# GlDropdown selection regression: headless GlCanvas + synthetic mouse events.
# Links the same GlUi sources as VdWindowTests; no window is shown.
find_package(Qt6 QUIET COMPONENTS OpenGL OpenGLWidgets Svg Sql Network)
if(TARGET Qt6::OpenGLWidgets AND TARGET Qt6::Multimedia AND TARGET Qt6::Widgets AND TARGET Qt6::Concurrent
   AND TARGET Qt6::Svg AND TARGET Qt6::Sql AND TARGET Qt6::Network)
    set(MOTIVA_SRC ../src)
    set(MOTIVA_INC ../include)
    qt_add_executable(GlDropdownTests
        GlDropdownTests.cpp
        ${MOTIVA_SRC}/GlUi.cpp ${MOTIVA_INC}/GlUi.h
        ${MOTIVA_SRC}/GlWindow.cpp ${MOTIVA_INC}/GlWindow.h
        ${MOTIVA_SRC}/GlPopups.cpp ${MOTIVA_INC}/GlPopups.h
        ${MOTIVA_SRC}/GlColor.cpp ${MOTIVA_INC}/GlColor.h
        ${MOTIVA_SRC}/Theme.cpp ${MOTIVA_INC}/Theme.h
        ${MOTIVA_SRC}/ThemeCustomization.cpp
        ${MOTIVA_SRC}/PreviewSource.cpp ${MOTIVA_INC}/PreviewSource.h
        ${MOTIVA_SRC}/VideoPlayer.cpp ${MOTIVA_INC}/VideoPlayer.h
        ${MOTIVA_SRC}/D3DWallpaperRenderer.cpp ${MOTIVA_INC}/D3DWallpaperRenderer.h
        ${MOTIVA_SRC}/BinaryRainConfig.cpp ${MOTIVA_INC}/BinaryRainConfig.h
        ${MOTIVA_SRC}/BinaryRainEngine.cpp ${MOTIVA_INC}/BinaryRainEngine.h)
    target_include_directories(GlDropdownTests PRIVATE ${MOTIVA_INC})
    target_link_libraries(GlDropdownTests PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets
        Qt6::Multimedia Qt6::Concurrent Qt6::Svg Qt6::Sql Qt6::Network Qt6::Test
        d3d11 dxgi dcomp d3dcompiler ole32 User32 Gdi32 Dwmapi)
endif()

# Performance-intelligence layer (profile verify/store/rollback, probe consent,
# sync against scripts/tools/mock-perf). Needs Qt Network + Python "cryptography".
find_package(Qt6 QUIET COMPONENTS Network)
if(TARGET Qt6::Network)
    qt_add_executable(PerfIntelligenceTests
        PerfIntelligenceTests.cpp
        ../src/PerfProfile.cpp ../src/ProfileStore.cpp ../src/PerfProbe.cpp ../src/ProfileSync.cpp ../src/VideoApplyTelemetry.cpp ../src/BrowserApplyTracker.cpp
        ../include/ProfileStore.h ../include/PerfProbe.h ../include/ProfileSync.h ../include/VideoApplyTelemetry.h ../include/BrowserApplyTracker.h ../include/AttachProfileEvidence.h)
    target_include_directories(PerfIntelligenceTests PRIVATE ../include)
    target_compile_definitions(PerfIntelligenceTests PRIVATE MOCK_PERF_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../tools/mock-perf")
    target_link_libraries(PerfIntelligenceTests PRIVATE Qt6::Core Qt6::Network Qt6::Test bcrypt dxgi)
endif()

# Optional Rust library: C++ loader tests plus a plain-C boundary check.
#   cmake ... -DMOTIVA_ENABLE_RUST=ON ; run NativeBridgeTests and
#   NativeAbiCheck <build dir>/motiva_native.dll (Rust unit tests: cargo test).
option(MOTIVA_ENABLE_RUST "Test the optional Rust library" OFF)
if(MOTIVA_ENABLE_RUST)
    enable_language(C)
    add_subdirectory(../../native native)
    set(NATIVE_INC ${CMAKE_CURRENT_SOURCE_DIR}/../../native/include)

    add_library(mn_fake_abi SHARED ../../native/tests/fake_abi.c)

    add_executable(NativeAbiCheck ../../native/tests/abi_check.c)
    target_include_directories(NativeAbiCheck PRIVATE ${NATIVE_INC})
    add_dependencies(NativeAbiCheck motiva_native_dll)

    qt_add_executable(NativeBridgeTests NativeBridgeTests.cpp ../src/NativeBridge.cpp ../include/NativeBridge.h)
    target_include_directories(NativeBridgeTests PRIVATE ../include ${NATIVE_INC})
    target_compile_definitions(NativeBridgeTests PRIVATE
        NATIVE_DLL="${MOTIVA_NATIVE_DLL}" FAKE_ABI_DLL="$<TARGET_FILE:mn_fake_abi>")
    target_link_libraries(NativeBridgeTests PRIVATE Qt6::Core Qt6::Test)
    add_dependencies(NativeBridgeTests motiva_native_dll mn_fake_abi)
endif()

# SHA-256 (Windows CNG) and the local backup provider that uses it.
qt_add_executable(BackupHashTests
    BackupHashTests.cpp
    ../src/Sha256.cpp ../src/LocalBackupProvider.cpp)
target_include_directories(BackupHashTests PRIVATE ../include)
target_link_libraries(BackupHashTests PRIVATE Qt6::Core Qt6::Test bcrypt)

# Playlist Shuffle Mode: real library/model/rotation on temporary .mtv files.
find_package(Qt6 QUIET COMPONENTS Sql Widgets Multimedia Concurrent)
if(TARGET Qt6::Sql AND TARGET Qt6::Widgets AND TARGET Qt6::Multimedia AND TARGET Qt6::Concurrent)
    qt_add_executable(PlaylistShuffleTests
        PlaylistShuffleTests.cpp
        ../src/LibraryDatabase.cpp ../src/PlaylistModel.cpp ../include/PlaylistModel.h
        ../src/PlaylistLibrary.cpp ../include/PlaylistLibrary.h
        ../src/PlaylistRotation.cpp ../include/PlaylistRotation.h
        ../src/VideoPlayer.cpp ../include/VideoPlayer.h
        ../src/D3DWallpaperRenderer.cpp ../include/D3DWallpaperRenderer.h
        ../src/BinaryRainConfig.cpp ../src/BinaryRainEngine.cpp)
    target_include_directories(PlaylistShuffleTests PRIVATE ../include)
    target_link_libraries(PlaylistShuffleTests PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Sql Qt6::Test
        Qt6::Multimedia Qt6::Concurrent d3d11 dxgi dcomp d3dcompiler ole32 shell32 uuid User32 Gdi32 Dwmapi Wtsapi32)
endif()

# Desktop occlusion: pure region/policy logic plus real-window detection.
qt_add_executable(OcclusionTests OcclusionTests.cpp ../src/OcclusionMonitor.cpp ../include/OcclusionMonitor.h)
target_include_directories(OcclusionTests PRIVATE ../include)
target_link_libraries(OcclusionTests PRIVATE Qt6::Core Qt6::Test dwmapi User32 Gdi32)

# Living Workspace (M04-T01): pure snap engine (grid rounding, inclusive tolerance, neighbour alignment). No Win32.
qt_add_executable(WorkspaceSnapTests WorkspaceSnapTests.cpp
    ../src/workspace/organization/SnapEngine.cpp ../include/workspace/organization/SnapEngine.h
    ../include/workspace/Types.h)
target_include_directories(WorkspaceSnapTests PRIVATE ../include)
target_link_libraries(WorkspaceSnapTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M04-T02): pure icon spatial layout engine (spiral search max 64 steps,
# clamp to visible bounds, snapping via SnapEngine). Deterministic. No Win32.
qt_add_executable(WorkspaceLayoutEngineTests WorkspaceLayoutEngineTests.cpp
    ../src/workspace/organization/IconSpatialLayoutEngine.cpp ../include/workspace/organization/IconSpatialLayoutEngine.h
    ../src/workspace/organization/SnapEngine.cpp ../include/workspace/organization/SnapEngine.h
    ../include/workspace/Types.h)
target_include_directories(WorkspaceLayoutEngineTests PRIVATE ../include)
target_link_libraries(WorkspaceLayoutEngineTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M04-T03): pure region CRUD, half-open overlap warning (touching edges are not
# overlap), 200-region limit, unknown-id errors. No Win32.
qt_add_executable(WorkspaceRegionTests WorkspaceRegionTests.cpp
    ../src/workspace/organization/SpatialRegionManager.cpp ../include/workspace/organization/SpatialRegionManager.h
    ../include/workspace/Types.h)
target_include_directories(WorkspaceRegionTests PRIVATE ../include)
target_link_libraries(WorkspaceRegionTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M04-T04): pure smart groups (one group per item, anchor + offsets, partial state
# reported as missing, delete releases members, unknown-id errors). Unit tests only. No Win32.
qt_add_executable(WorkspaceGroupTests WorkspaceGroupTests.cpp
    ../src/workspace/organization/SmartGroupManager.cpp ../include/workspace/organization/SmartGroupManager.h
    ../include/workspace/WorkspaceModel.h ../include/workspace/CoordinateEngine.h ../include/workspace/Types.h)
target_include_directories(WorkspaceGroupTests PRIVATE ../include)
target_link_libraries(WorkspaceGroupTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M04-T05): group move command. One batch per group, per-member outcomes,
# partial marking (never silent loss), revert from pre-move positions. Fake controller only. No Win32.
qt_add_executable(WorkspaceGroupMoveTests WorkspaceGroupMoveTests.cpp
    ../src/workspace/organization/GroupMoveCommand.cpp ../include/workspace/organization/GroupMoveCommand.h
    ../src/workspace/organization/SmartGroupManager.cpp ../include/workspace/organization/SmartGroupManager.h
    ../src/workspace/CoordinateEngine.cpp ../include/workspace/CoordinateEngine.h
    ../src/workspace/WorkspaceModel.cpp ../include/workspace/WorkspaceModel.h
    ../include/workspace/NativeIconPositionController.h ../include/workspace/ShellStateReconciler.h
    ../include/workspace/ShellPort.h ../include/workspace/Types.h)
target_include_directories(WorkspaceGroupMoveTests PRIVATE ../include)
target_link_libraries(WorkspaceGroupMoveTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M04-T06): pure conflict resolution rules, one group of tests per row of the
# ORGANIZATION section 6 table (rows 4, 6 and 7 live in the identity, region and group move sources).
# Unit tests only. No Win32.
qt_add_executable(WorkspaceConflictTests WorkspaceConflictTests.cpp
    ../src/workspace/organization/ConflictResolver.cpp ../include/workspace/organization/ConflictResolver.h
    ../src/workspace/organization/IconSpatialLayoutEngine.cpp ../include/workspace/organization/IconSpatialLayoutEngine.h
    ../src/workspace/organization/SnapEngine.cpp ../include/workspace/organization/SnapEngine.h
    ../src/workspace/organization/SpatialRegionManager.cpp ../include/workspace/organization/SpatialRegionManager.h
    ../src/workspace/organization/GroupMoveCommand.cpp ../include/workspace/organization/GroupMoveCommand.h
    ../src/workspace/organization/SmartGroupManager.cpp ../include/workspace/organization/SmartGroupManager.h
    ../src/workspace/CoordinateEngine.cpp ../include/workspace/CoordinateEngine.h
    ../src/workspace/IdentityResolver.cpp ../include/workspace/IdentityResolver.h
    ../include/workspace/Types.h)
target_include_directories(WorkspaceConflictTests PRIVATE ../include)
target_link_libraries(WorkspaceConflictTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M02-T01): pure coordinate engine (workspace <-> shell px). No Win32.
qt_add_executable(WorkspaceCoordinateTests WorkspaceCoordinateTests.cpp ../src/workspace/CoordinateEngine.cpp ../include/workspace/CoordinateEngine.h ../include/workspace/Types.h)
target_include_directories(WorkspaceCoordinateTests PRIVATE ../include)
target_link_libraries(WorkspaceCoordinateTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M03-T01): pure viewport camera (pan, zoom, clamp, aspect, bounds). No Win32.
qt_add_executable(WorkspaceViewportTests WorkspaceViewportTests.cpp
    ../src/workspace/viewport/ViewportCamera.cpp ../include/workspace/viewport/ViewportCamera.h
    ../include/workspace/Types.h)
target_include_directories(WorkspaceViewportTests PRIVATE ../include)
target_link_libraries(WorkspaceViewportTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M03-T02): pure monitor topology manager, diff and 500 ms debounce. No Win32.
qt_add_executable(WorkspaceTopologyTests WorkspaceTopologyTests.cpp
    ../src/workspace/viewport/MonitorTopologyManager.cpp ../include/workspace/viewport/MonitorTopologyManager.h)
target_include_directories(WorkspaceTopologyTests PRIVATE ../include)
target_link_libraries(WorkspaceTopologyTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M03-T03): per-monitor viewport records (ViewportCamera per monitor ID),
# survive unplug/replug, re-clamp on resolution change, text serialization, corrupt reset. No Win32.
qt_add_executable(WorkspaceViewportRecordsTests WorkspaceViewportRecordsTests.cpp
    ../src/workspace/viewport/MonitorViewportManager.cpp ../include/workspace/viewport/MonitorViewportManager.h
    ../src/workspace/viewport/ViewportCamera.cpp ../include/workspace/viewport/ViewportCamera.h
    ../src/workspace/viewport/MonitorTopologyManager.cpp ../include/workspace/viewport/MonitorTopologyManager.h
    ../include/workspace/Types.h)
target_include_directories(WorkspaceViewportRecordsTests PRIVATE ../include)
target_link_libraries(WorkspaceViewportRecordsTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M05-T01): pure ambient scene engine (per-monitor visible rect, clipped region
# outlines in monitor-local pixels, labels). Data only: no drawing, no Qt GUI, no Win32.
qt_add_executable(WorkspaceAmbientTests WorkspaceAmbientTests.cpp
    ../src/workspace/ambient/AmbientSceneEngine.cpp ../include/workspace/ambient/AmbientSceneEngine.h
    ../src/workspace/organization/SpatialRegionManager.cpp ../include/workspace/organization/SpatialRegionManager.h
    ../src/workspace/viewport/MonitorViewportManager.cpp ../include/workspace/viewport/MonitorViewportManager.h
    ../src/workspace/viewport/ViewportCamera.cpp ../include/workspace/viewport/ViewportCamera.h
    ../src/workspace/viewport/MonitorTopologyManager.cpp ../include/workspace/viewport/MonitorTopologyManager.h
    ../include/workspace/Types.h)
target_include_directories(WorkspaceAmbientTests PRIVATE ../include)
target_link_libraries(WorkspaceAmbientTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M05-T02): ambient sink interface and null sink. A pipeline wired to the null
# sink must match a pipeline with no sink (engine output and other-component calls). Counting fake
# sink for comparison. Pure: no drawing, no Qt GUI, no Win32, no wallpaper code.
qt_add_executable(WorkspaceAmbientSinkTests WorkspaceAmbientSinkTests.cpp
    ../src/workspace/ambient/AmbientSceneEngine.cpp ../include/workspace/ambient/AmbientSceneEngine.h
    ../include/workspace/ambient/IAmbientSceneSink.h ../include/workspace/ambient/NullAmbientSceneSink.h
    ../src/workspace/organization/SpatialRegionManager.cpp ../include/workspace/organization/SpatialRegionManager.h
    ../src/workspace/viewport/MonitorViewportManager.cpp ../include/workspace/viewport/MonitorViewportManager.h
    ../src/workspace/viewport/ViewportCamera.cpp ../include/workspace/viewport/ViewportCamera.h
    ../src/workspace/viewport/MonitorTopologyManager.cpp ../include/workspace/viewport/MonitorTopologyManager.h
    ../include/workspace/Types.h)
target_include_directories(WorkspaceAmbientSinkTests PRIVATE ../include)
target_link_libraries(WorkspaceAmbientSinkTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M05-T03): ambient overlay geometry (pure), CPU canvas rasterization used by the
# renderer hook (QtGui only, no D3D/Win32), and a CPU timing of the canvas build. The renderer hook
# itself is in D3DWallpaperRenderer and is NOT covered here (needs a live DComp surface).
qt_add_executable(WorkspaceAmbientOverlayTests WorkspaceAmbientOverlayTests.cpp
    ../src/workspace/ambient/AmbientSceneEngine.cpp ../include/workspace/ambient/AmbientSceneEngine.h
    ../include/workspace/ambient/AmbientOverlayGeometry.h ../include/workspace/ambient/AmbientOverlayCanvas.h
    ../src/workspace/organization/SpatialRegionManager.cpp ../include/workspace/organization/SpatialRegionManager.h
    ../src/workspace/viewport/MonitorViewportManager.cpp ../include/workspace/viewport/MonitorViewportManager.h
    ../src/workspace/viewport/ViewportCamera.cpp ../include/workspace/viewport/ViewportCamera.h
    ../src/workspace/viewport/MonitorTopologyManager.cpp ../include/workspace/viewport/MonitorTopologyManager.h
    ../include/workspace/Types.h)
target_include_directories(WorkspaceAmbientOverlayTests PRIVATE ../include)
target_link_libraries(WorkspaceAmbientOverlayTests PRIVATE Qt6::Core Qt6::Gui Qt6::Test)

# Living Workspace (M05-T04): coordinator that routes per-monitor AmbientScene output to the sink
# bound to the same stable monitor ID. Fake sinks only: pure, no Qt GUI, no Win32, no wallpaper code.
qt_add_executable(WorkspaceVisualCoordinatorTests WorkspaceVisualCoordinatorTests.cpp
    ../src/workspace/ambient/WorkspaceVisualCoordinator.cpp ../include/workspace/ambient/WorkspaceVisualCoordinator.h
    ../src/workspace/ambient/AmbientSceneEngine.cpp ../include/workspace/ambient/AmbientSceneEngine.h
    ../include/workspace/ambient/IAmbientSceneSink.h ../include/workspace/ambient/NullAmbientSceneSink.h
    ../src/workspace/organization/SpatialRegionManager.cpp ../include/workspace/organization/SpatialRegionManager.h
    ../src/workspace/viewport/MonitorViewportManager.cpp ../include/workspace/viewport/MonitorViewportManager.h
    ../src/workspace/viewport/ViewportCamera.cpp ../include/workspace/viewport/ViewportCamera.h
    ../src/workspace/viewport/MonitorTopologyManager.cpp ../include/workspace/viewport/MonitorTopologyManager.h
    ../include/workspace/Types.h)
target_include_directories(WorkspaceVisualCoordinatorTests PRIVATE ../include)
target_link_libraries(WorkspaceVisualCoordinatorTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M03-T04): viewport mode controller (independent / connected / hybrid).
# Zero icon writes on every mode switch (fake IconWriter), in-memory snapshot restore. No Win32.
qt_add_executable(WorkspaceModeTests WorkspaceModeTests.cpp
    ../src/workspace/viewport/ViewportModeController.cpp ../include/workspace/viewport/ViewportModeController.h
    ../src/workspace/viewport/MonitorViewportManager.cpp ../include/workspace/viewport/MonitorViewportManager.h
    ../src/workspace/viewport/ViewportCamera.cpp ../include/workspace/viewport/ViewportCamera.h
    ../src/workspace/viewport/MonitorTopologyManager.cpp ../include/workspace/viewport/MonitorTopologyManager.h
    ../include/workspace/Types.h)
target_include_directories(WorkspaceModeTests PRIVATE ../include)
target_link_libraries(WorkspaceModeTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M03-T05): connected-mode maths. One shared rectangle across monitors,
# shared <-> monitor-local conversion, gap and outside rejection. Pure C++, no Win32.
qt_add_executable(WorkspaceConnectedTests WorkspaceConnectedTests.cpp
    ../src/workspace/viewport/ConnectedLayout.cpp ../include/workspace/viewport/ConnectedLayout.h
    ../src/workspace/viewport/ViewportCamera.cpp ../include/workspace/viewport/ViewportCamera.h
    ../src/workspace/viewport/MonitorTopologyManager.cpp ../include/workspace/viewport/MonitorTopologyManager.h
    ../include/workspace/Types.h)
target_include_directories(WorkspaceConnectedTests PRIVATE ../include)
target_link_libraries(WorkspaceConnectedTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M03-T06): independent mode. Per-monitor records feed only the AmbientScene
# sink (fake here); zero icon writes; disconnected monitors stop being fed. No Win32.
qt_add_executable(WorkspaceIndependentTests WorkspaceIndependentTests.cpp
    ../src/workspace/viewport/IndependentViewportController.cpp ../include/workspace/viewport/IndependentViewportController.h
    ../src/workspace/viewport/ViewportModeController.cpp ../include/workspace/viewport/ViewportModeController.h
    ../src/workspace/viewport/MonitorViewportManager.cpp ../include/workspace/viewport/MonitorViewportManager.h
    ../src/workspace/viewport/ViewportCamera.cpp ../include/workspace/viewport/ViewportCamera.h
    ../src/workspace/viewport/MonitorTopologyManager.cpp ../include/workspace/viewport/MonitorTopologyManager.h
    ../include/workspace/Types.h)
target_include_directories(WorkspaceIndependentTests PRIVATE ../include)
target_link_libraries(WorkspaceIndependentTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M02-T02): in-memory model and state manager. Pure C++, no Win32.
qt_add_executable(WorkspaceModelTests WorkspaceModelTests.cpp
    ../src/workspace/CoordinateEngine.cpp ../include/workspace/CoordinateEngine.h ../include/workspace/Types.h
    ../src/workspace/WorkspaceModel.cpp ../include/workspace/WorkspaceModel.h
    ../src/workspace/WorkspaceStateManager.cpp ../include/workspace/WorkspaceStateManager.h)
target_include_directories(WorkspaceModelTests PRIVATE ../include)
target_link_libraries(WorkspaceModelTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M02-T03): atomic SQLite layout persistence with checksum and schema checks.
qt_add_executable(WorkspacePersistenceTests WorkspacePersistenceTests.cpp
    ../src/workspace/LayoutPersistence.cpp ../include/workspace/LayoutPersistence.h
    ../src/workspace/WorkspaceModel.cpp ../include/workspace/WorkspaceModel.h
    ../src/workspace/CoordinateEngine.cpp ../include/workspace/CoordinateEngine.h ../include/workspace/Types.h)
target_include_directories(WorkspacePersistenceTests PRIVATE ../include)
target_link_libraries(WorkspacePersistenceTests PRIVATE Qt6::Core Qt6::Sql Qt6::Test)

# Living Workspace (M02-T04): recovery manager (quarantine, last-known-good, backup rotation, fallback).
qt_add_executable(WorkspaceRecoveryTests WorkspaceRecoveryTests.cpp
    ../src/workspace/WorkspaceRecoveryManager.cpp ../include/workspace/WorkspaceRecoveryManager.h
    ../src/workspace/LayoutPersistence.cpp ../include/workspace/LayoutPersistence.h
    ../src/workspace/WorkspaceModel.cpp ../include/workspace/WorkspaceModel.h
    ../src/workspace/CoordinateEngine.cpp ../include/workspace/CoordinateEngine.h ../include/workspace/Types.h)
target_include_directories(WorkspaceRecoveryTests PRIVATE ../include)
target_link_libraries(WorkspaceRecoveryTests PRIVATE Qt6::Core Qt6::Sql Qt6::Test)

# Living Workspace (M06-T05): upgrade drill, older-schema database through the migration hook.
qt_add_executable(WorkspaceUpgradeDrillTests WorkspaceUpgradeDrillTests.cpp
    ../src/workspace/WorkspaceRecoveryManager.cpp ../src/workspace/LayoutPersistence.cpp
    ../src/workspace/WorkspaceModel.cpp ../src/workspace/CoordinateEngine.cpp)
target_include_directories(WorkspaceUpgradeDrillTests PRIVATE ../include)
target_link_libraries(WorkspaceUpgradeDrillTests PRIVATE Qt6::Core Qt6::Sql Qt6::Test)

# Living Workspace (M02-T05): identity keys (normalized parsing name + type) and rename candidates. Pure, no Win32.
qt_add_executable(WorkspaceIdentityTests WorkspaceIdentityTests.cpp
    ../src/workspace/IdentityResolver.cpp ../include/workspace/IdentityResolver.h)
target_include_directories(WorkspaceIdentityTests PRIVATE ../include)
target_link_libraries(WorkspaceIdentityTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M02-T06): pure reconciler (saved layout vs shell snapshot -> plan). No Win32.
qt_add_executable(WorkspaceReconcileTests WorkspaceReconcileTests.cpp
    ../src/workspace/ShellStateReconciler.cpp ../include/workspace/ShellStateReconciler.h
    ../src/workspace/WorkspaceModel.cpp ../include/workspace/WorkspaceModel.h
    ../src/workspace/CoordinateEngine.cpp ../include/workspace/CoordinateEngine.h ../include/workspace/Types.h)
target_include_directories(WorkspaceReconcileTests PRIVATE ../include)
target_link_libraries(WorkspaceReconcileTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M02-T07): shell port contract, position controller (verify, visible-only,
# abort threshold), explorer lifecycle monitor. Fake port only; no Win32.
qt_add_executable(WorkspaceShellAdapterTests WorkspaceShellAdapterTests.cpp
    ../src/workspace/NativeIconPositionController.cpp ../include/workspace/NativeIconPositionController.h
    ../src/workspace/ExplorerLifecycleMonitor.cpp ../include/workspace/ExplorerLifecycleMonitor.h
    ../include/workspace/ShellPort.h ../include/workspace/ShellStateReconciler.h
    ../src/workspace/ShellStateReconciler.cpp ../src/workspace/WorkspaceModel.cpp ../include/workspace/WorkspaceModel.h
    ../src/workspace/CoordinateEngine.cpp ../include/workspace/CoordinateEngine.h ../include/workspace/Types.h)
target_include_directories(WorkspaceShellAdapterTests PRIVATE ../include)
target_link_libraries(WorkspaceShellAdapterTests PRIVATE Qt6::Core Qt6::Test)

# Living Workspace (M04-T07): pure icon interaction bridge (snapshots -> placed updates). Never writes.
qt_add_executable(WorkspaceInteractionTests WorkspaceInteractionTests.cpp
    ../src/workspace/organization/IconInteractionBridge.cpp ../include/workspace/organization/IconInteractionBridge.h
    ../src/workspace/ShellStateReconciler.cpp ../include/workspace/ShellStateReconciler.h
    ../include/workspace/ShellPort.h
    ../src/workspace/WorkspaceModel.cpp ../include/workspace/WorkspaceModel.h
    ../src/workspace/CoordinateEngine.cpp ../include/workspace/CoordinateEngine.h ../include/workspace/Types.h)
target_include_directories(WorkspaceInteractionTests PRIVATE ../include)
target_link_libraries(WorkspaceInteractionTests PRIVATE Qt6::Core Qt6::Test)

# M04-T08 still-image overlay follow-up: real D3D11/DComp renderer on a hidden window. Skips when no
# device. Known defect is marked QEXPECT_FAIL (see StillOverlayTests.cpp).
find_package(Qt6 QUIET COMPONENTS Gui Test Multimedia Concurrent)
if(TARGET Qt6::Gui AND TARGET Qt6::Test AND TARGET Qt6::Multimedia AND TARGET Qt6::Concurrent)
    qt_add_executable(StillOverlayTests
        StillOverlayTests.cpp
        ../src/D3DWallpaperRenderer.cpp ../include/D3DWallpaperRenderer.h
        ../src/workspace/ambient/AmbientSceneEngine.cpp ../include/workspace/ambient/AmbientSceneEngine.h
        ../src/workspace/organization/SpatialRegionManager.cpp ../include/workspace/organization/SpatialRegionManager.h
        ../src/workspace/viewport/MonitorViewportManager.cpp ../src/workspace/viewport/ViewportCamera.cpp
        ../src/workspace/viewport/MonitorTopologyManager.cpp)
    target_include_directories(StillOverlayTests PRIVATE ../include)
    target_link_libraries(StillOverlayTests PRIVATE Qt6::Core Qt6::Gui Qt6::Test Qt6::Multimedia Qt6::Concurrent
        d3d11 dxgi dcomp d3dcompiler ole32 User32 Gdi32 Dwmapi)
endif()

# Living Workspace (M06-T01): Explorer restart soak harness. Unit tests use the in-memory desktop
# (soak/SoakFakes.h) only. WorkspaceSoakTool runs a dry-run by default; its --live mode touches the
# real desktop and needs explicit user approval per run (D-018).
set(WS_SOAK_CORE soak/ExplorerRestartSoak.cpp soak/ExplorerRestartSoak.h soak/SoakFakes.h
    ../src/workspace/NativeIconPositionController.cpp ../include/workspace/NativeIconPositionController.h
    ../include/workspace/ShellPort.h ../include/workspace/ShellStateReconciler.h ../include/workspace/Types.h)
qt_add_executable(WorkspaceSoakTests WorkspaceSoakTests.cpp ${WS_SOAK_CORE})
target_include_directories(WorkspaceSoakTests PRIVATE ../include .)
target_link_libraries(WorkspaceSoakTests PRIVATE Qt6::Core Qt6::Test)

qt_add_executable(WorkspaceSoakTool soak/WorkspaceSoakTool.cpp ${WS_SOAK_CORE}
    soak/NativeSoakEnvironment.cpp soak/NativeSoakEnvironment.h
    ../src/workspace/NativeDesktopPort.cpp ../include/workspace/NativeDesktopPort.h
    ../src/workspace/IdentityResolver.cpp ../include/workspace/IdentityResolver.h)
target_include_directories(WorkspaceSoakTool PRIVATE ../include .)
target_link_libraries(WorkspaceSoakTool PRIVATE Qt6::Core ole32 oleaut32 shell32 shlwapi uuid)

# Living Workspace (M06-T02): corruption drill (truncation, bit flips, wrong schema, file locks, read-only folder). Temp dirs only.
qt_add_executable(WorkspaceCorruptionTests WorkspaceCorruptionTests.cpp
    ../src/workspace/WorkspaceRecoveryManager.cpp ../include/workspace/WorkspaceRecoveryManager.h
    ../src/workspace/LayoutPersistence.cpp ../include/workspace/LayoutPersistence.h
    ../src/workspace/WorkspaceModel.cpp ../include/workspace/WorkspaceModel.h
    ../src/workspace/CoordinateEngine.cpp ../include/workspace/CoordinateEngine.h ../include/workspace/Types.h)
target_include_directories(WorkspaceCorruptionTests PRIVATE ../include)
target_link_libraries(WorkspaceCorruptionTests PRIVATE Qt6::Core Qt6::Sql Qt6::Test)

# Living Workspace (TASK-032): restore written positions after an Explorer restart. Fake port only.
qt_add_executable(WorkspaceRestoreTests WorkspaceRestoreTests.cpp
    ../src/workspace/PositionRestorer.cpp ../include/workspace/PositionRestorer.h
    ../include/workspace/WrittenPositionStore.h
    ../src/workspace/NativeIconPositionController.cpp ../src/workspace/ExplorerLifecycleMonitor.cpp
    ../src/workspace/WorkspaceRecoveryManager.cpp ../src/workspace/LayoutPersistence.cpp
    ../src/workspace/WorkspaceModel.cpp ../src/workspace/CoordinateEngine.cpp)
target_include_directories(WorkspaceRestoreTests PRIVATE ../include)
target_link_libraries(WorkspaceRestoreTests PRIVATE Qt6::Core Qt6::Sql Qt6::Test)
