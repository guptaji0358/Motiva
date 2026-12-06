# Rust / C integration: investigation and proposal

Date: 2026-11-27. Status: phases 1 and 2 are covered here. A minimal phase 3 scaffold was then added
on request (section 9); it is **off by default** and no feature uses it. Phases 4-6 are not started.
Sections 1-5 describe the state before the scaffold.

## 1. Current architecture (relevant parts)

- C++17, Qt 6.12.0, Qt MinGW 13.1 (links `msvcrt`). Windows only. About 43k lines of C++/headers.
- Targets: `Motiva`, `MotivaShell.dll`, `MotivaBrowserHost.exe`, `MotivaLauncher.exe`.
- Threads: GUI thread owns SQLite and widgets; one render thread per wallpaper window; QtConcurrent and
  small dedicated pools for decode conversion, backup, cleanup, thumbnails and probes.
- Win32 is already isolated (`WindowsDesktopWallpaper`, `WindowsShellIntegration`, `BrowserIntegration`).
  There is no C source and no C-library or vendor-SDK integration.

## 2. Hardware code

Present: power source and battery notifications, session lock/unlock notifications, Direct3D 11 /
DirectComposition, DXGI adapter vendor and RAM size (`PerfProbe`).

Not present (source search): USB, serial, Bluetooth/BLE, HID, sensors, device arrival/removal.
**No Motiva feature consumes such devices.** A device layer today would be unused code with its own
security surface. It should start from a named feature ("react to device X").

## 3. Measurements

Machine: i5-12450H, 15.7 GB RAM. Release builds, Qt MinGW 13.1. Throwaway harness outside the repo;
`Motiva.exe` was running, so figures are noisy.

SHA-256, 512 MiB in 1 MiB chunks, in memory, 3 runs (digests matched):

| Implementation | MiB/s |
|---|---|
| `QCryptographicHash` (used by local backup) | 105 - 167 |
| Windows BCrypt (`bcrypt`, already linked) | 899 - 1748 |

Roughly 8-17x. This is hashing alone. Backup also reads and writes the file, so the end-to-end gain
depends on disk speed and has **not** been measured. App backup uses 4 MiB chunks.

Synthetic QImage cost per frame (200 iterations, includes allocation):

| Size | Deep copy | RGBA8888 to RGB32 |
|---|---|---|
| 1920x1080 | 2.5 ms | 3.5 ms |
| 3840x2160 | 9.9 ms | 15.3 ms |

The real path is `QVideoFrame::toImage()` plus conversion on a pool thread, then `UpdateSubresource`.
It was **not** profiled. The synthetic figures only show that avoiding CPU frames (D3D11 texture
sharing) is the candidate worth profiling. That is graphics API work, independent of language.

Running deployed app, one snapshot, activity unknown: working set 158 MB, private 365 MB, peak
working set 614 MB, 15 threads. No leak, fragmentation, contention or allocation profiling was done.

## 4. Toolchain feasibility

- Installed: `rustc`/`cargo` 1.100.0 from MSYS2 UCRT64 (host `x86_64-pc-windows-gnu`). No `rustup`,
  `cbindgen`, `clang` or MSVC on PATH.
- Spike (dependency-free crate, C caller built with Qt GCC 13.1):
  - `cdylib` DLL: links and runs; null-pointer check returned the error code. The DLL imports the UCRT
    (`api-ms-win-crt-*`).
  - `staticlib`: links and runs only with `-lsynchronization -lntdll -luserenv -lws2_32`; fails without
    `synchronization`. It mixes a UCRT-built Rust std into an `msvcrt` program.
- Not tested: linking from the Motiva CMake build, crates with dependencies, panics, threads,
  deployment, clean-machine run.

## 5. Recommendation

Do not add Rust or C yet. Nothing measured needs them.

1. **Backup hashing:** switch to BCrypt in C++ behind a small incremental-hash class, then benchmark a
   real backup before and after. No new language or dependency.
2. **Video pipeline:** profile CPU time and copies during playback before choosing a design.
3. **Memory:** record working set / private bytes over a long session before any pool or allocator.
   `BinaryRainEngine` already reuses a frame buffer pool.
4. **Rust:** introduce it with the first new component that parses untrusted data or talks to a device.

**Item 1 is done (2026-11-27).** `LocalBackupProvider` hashes through `Sha256`
(`scripts/src/Sha256.cpp`). The real `store` and `restore` on a 512 MiB random file, 10 runs per
build, old and new alternated:

| Operation (median) | Before | After |
|---|---|---|
| `store` | 3.15 s | 0.55 s |
| `restore` | 4.07 s | 0.68 s |

Digests matched. The source was in the OS file cache, writes were not forced to disk, and the test
ran on drive C: (drive type not checked). A slow drive will show a smaller gain.
`BackupHashTests` (12 passed) checks digests against `QCryptographicHash`, round trips, a damaged
copy and cancellation. A CNG failure itself is not simulated.

## 6. Design (approved; the scaffold follows it, differences in section 9)

| Language | Owns |
|---|---|
| C++ (existing) | UI, orchestration, Qt, D3D, shell, persistence |
| Rust | New self-contained services only (device I/O, untrusted-data parsing) |
| C ABI | The boundary only; C sources only if a vendor SDK requires them |

Layout: one crate, `native/motiva-native/` (`cdylib`), plus a hand-written
`native/include/motiva_native.h`. Split into more crates only when a second responsibility exists.
Existing code stays where it is; no `memory-engine` or `performance-engine` placeholders.

Build: CMake option `MOTIVA_ENABLE_RUST` (default OFF), `add_custom_command` calling
`cargo build --release --locked --offline`, an imported target, and `Deploy.ps1` plus installer lists
updated for the DLL. With the option OFF the app builds exactly as today. A DLL is preferred over a
static library because it keeps the two C runtimes apart. Pin the toolchain version first.

### FFI contract

- `extern "C"`, `mn_` prefix, `mn_abi_version()` checked at load.
- Only fixed-width integers, `size_t`, `#[repr(C)]` structs carrying a `struct_size`, opaque handles.
- Every call returns an `int32_t` status (0 = OK). Detail text is copied into a caller buffer.
- Whoever allocates frees: each `mn_x_create` has `mn_x_destroy`. No cross-boundary `free`.
- Buffers are pointer plus length, borrowed for the call only. Null and length are checked.
- No panic or C++ exception crosses the boundary (`catch_unwind` at every entry; callbacks `noexcept`).
- Each handle documents its thread affinity. Callbacks arrive on Rust threads; C++ queues them to the GUI
  thread. Shutdown order: cancel, join, destroy, unload.
- `unsafe` is confined to the FFI module.

## 7. Risks

- Two toolchains and two C runtimes; MSYS2 updates can change Rust under the project.
- Deployment and installer file lists must follow any new DLL.
- Crates.io dependencies conflict with the offline preference unless vendored.
- A BCrypt change touches backup integrity: keep tests proving digests match existing stored objects.

## 8. Gates for later phases

Phase 3 starts only with an approved feature. Each later change needs: a before/after benchmark, unit
and FFI boundary tests (null, short buffer, double destroy), simulated-device tests for any hardware
layer, and the existing regression suites passing.

## 9. The scaffold

| Path | Content |
|---|---|
| `native/motiva-native/` | Crate, no dependencies. `src/ffi.rs` is the only place `unsafe` is allowed |
| `native/include/motiva_native.h` | The C contract: ABI version 1, `mn_abi_version`, `mn_version`, `mn_sum_bytes` |
| `native/CMakeLists.txt` | Runs cargo; puts `motiva_native.dll` in the build directory |
| `scripts/include/NativeBridge.h`, `scripts/src/NativeBridge.cpp` | C++ loader |
| `native/tests/`, `scripts/tests/NativeBridgeTests.cpp` | Plain-C boundary check, fake wrong-ABI DLL, C++ tests |

`mn_sum_bytes` only proves data exchange. At startup the app loads the DLL, checks it and logs a
`[Native]` line; a failure is a warning and the app continues.

Differences from section 6: the DLL is loaded at run time (`QLibrary`, full path beside the exe)
instead of through a CMake imported target, so a missing file cannot stop Motiva starting. There are
no handles, structs or callbacks yet, so those contract rules have no code.

Build and test (PowerShell or Bash, Qt tools on PATH as for a normal build):

```
cmake -S . -B <dir> -G Ninja -DCMAKE_PREFIX_PATH=<Qt kit> -DCMAKE_BUILD_TYPE=Release -DMOTIVA_ENABLE_RUST=ON
cargo test --manifest-path native/motiva-native/Cargo.toml --locked --offline
cmake -S scripts/tests -B <dir2> -G Ninja -DCMAKE_PREFIX_PATH=<Qt kit> -DMOTIVA_ENABLE_RUST=ON
cmake --build <dir2> --target NativeBridgeTests NativeAbiCheck
<dir2>/NativeBridgeTests
<dir2>/NativeAbiCheck <dir2>/motiva_native.dll
```

`Deploy.ps1` ships the DLL only when the build's cache has the option ON, and aborts if it is missing.

Verified 2026-11-27: 3 Rust tests, clippy with warnings denied, 7 `NativeBridgeTests` results, the C
check (also against the deployed DLL), app builds with the option OFF and ON, `Deploy.ps1` into
scratch folders (ON ships the DLL; OFF ignores a leftover one; missing DLL aborts). The DLL imports
only Windows system and UCRT libraries.

Not verified: the app actually starting with the DLL (a second instance would hand off to the running
one), the installer, a clean machine, an MSVC or rustup toolchain. The LIAS `deploy-local`
automation does **not** copy the DLL.
