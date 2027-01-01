cmake_minimum_required(VERSION 3.21)
project(MotivaWorkspaceScaleBench LANGUAGES CXX)

# M06-T03 scale benchmark. Standalone and opt-in: not part of the Motiva build or of
# scripts/tests. Run it with run.ps1 in this folder.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 REQUIRED COMPONENTS Core Sql)

set(W ../../src/workspace)
qt_add_executable(WorkspaceScaleBench
    WorkspaceScaleBench.cpp
    ${W}/CoordinateEngine.cpp
    ${W}/IdentityResolver.cpp
    ${W}/LayoutPersistence.cpp
    ${W}/NativeDesktopPort.cpp
    ${W}/NativeIconPositionController.cpp
    ${W}/ShellStateReconciler.cpp
    ${W}/WorkspaceModel.cpp
    ${W}/WorkspaceRecoveryManager.cpp
    ${W}/organization/IconInteractionBridge.cpp
    ${W}/organization/IconSpatialLayoutEngine.cpp
    ${W}/organization/SnapEngine.cpp)
target_include_directories(WorkspaceScaleBench PRIVATE ../../include)
target_link_libraries(WorkspaceScaleBench PRIVATE Qt6::Core Qt6::Sql ole32 oleaut32 uuid shell32 shlwapi user32)
