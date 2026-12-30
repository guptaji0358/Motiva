# Qt location changed (29 December 2026)

**Current (30 December 2026):** Qt is at `E:\Tools\Frameworks\Qt` (`6.12.1\msvc2022_64`, CMake and Ninja under `Tools`);
the project builds with MSVC. The `E:\sdktest` paths below no longer exist.

Qt under `D:\Library\Qt6` was deleted. Update Qt paths in this project's configurations
(CMake presets and cache, build and run scripts, IDE settings, tests, packaging).

## Replacement available

| Old path | New path |
|---|---|
| `D:\Library\Qt6\6.12.0\msvc2022_64` | `E:\sdktest\Qt6\6.12.0\msvc2022_64` |
| `D:\Apps\Qt6\6.12.0\msvc2022_64` (older location) | `E:\sdktest\Qt6\6.12.0\msvc2022_64` |
| `C:\Qt\6.12.0\msvc2022_64` (older location) | `E:\sdktest\Qt6\6.12.0\msvc2022_64` |

`E:` is a removable drive and must be plugged in. After switching, delete the old CMake build folder and reconfigure.

## No replacement yet

- Any MinGW Qt kit (`mingw_64`, any version) and Qt 6.12.1.
- MinGW compilers (`Tools\mingw1310_64`, `Tools\mingw1510_64`).
- Qt's `CMake_64`, `Ninja` and Qt Creator under `D:\Library\Qt6\Tools`.

Do **not** put the MSVC path into a MinGW configuration: the two are not compatible. If this
project needs a MinGW kit or those tools, check whether they have been reinstalled; if not,
tell the user and ask where they are instead of guessing a path.
