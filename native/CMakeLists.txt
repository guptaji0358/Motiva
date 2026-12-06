# Builds motiva_native.dll with cargo into the top-level build directory.
# Added only when MOTIVA_ENABLE_RUST is ON (app and scripts/tests projects).
# Provides the target motiva_native_dll and the cache variable MOTIVA_NATIVE_DLL.
if(CMAKE_VERSION VERSION_LESS 3.25)
    message(FATAL_ERROR "MOTIVA_ENABLE_RUST needs CMake 3.25 or newer.")
endif()

find_program(MOTIVA_CARGO cargo HINTS "$ENV{CARGO_HOME}/bin" "$ENV{USERPROFILE}/.cargo/bin")
if(NOT MOTIVA_CARGO)
    message(FATAL_ERROR "MOTIVA_ENABLE_RUST is ON but cargo was not found. "
        "Pass -DMOTIVA_CARGO=<path to cargo.exe> or turn the option off.")
endif()
get_filename_component(_cargo_dir "${MOTIVA_CARGO}" DIRECTORY)

# A GNU-host Rust (e.g. MSYS2) must link with the GCC installed beside it, not
# with Qt's older GCC that is first on PATH while building Motiva.
set(_linker "")
if(EXISTS "${_cargo_dir}/gcc.exe")
    set(_linker "${_cargo_dir}/gcc.exe")
endif()
set(MOTIVA_RUST_LINKER "${_linker}" CACHE FILEPATH "Linker for the Rust library (empty = Rust's default)")

set(_env --modify "PATH=path_list_prepend:${_cargo_dir}")
if(EXISTS "${_cargo_dir}/rustc.exe")
    list(APPEND _env "RUSTC=${_cargo_dir}/rustc.exe")
endif()
if(MOTIVA_RUST_LINKER)
    list(APPEND _env "CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER=${MOTIVA_RUST_LINKER}")
endif()

set(_crate "${CMAKE_CURRENT_SOURCE_DIR}/motiva-native")
set(_target_dir "${CMAKE_BINARY_DIR}/rust")
set(MOTIVA_NATIVE_DLL "${CMAKE_BINARY_DIR}/motiva_native.dll" CACHE INTERNAL "")

add_custom_command(
    OUTPUT "${MOTIVA_NATIVE_DLL}"
    COMMAND ${CMAKE_COMMAND} -E env ${_env} --
            "${MOTIVA_CARGO}" build --release --locked --offline
            --manifest-path "${_crate}/Cargo.toml" --target-dir "${_target_dir}"
    COMMAND ${CMAKE_COMMAND} -E copy "${_target_dir}/release/motiva_native.dll" "${MOTIVA_NATIVE_DLL}"
    DEPENDS "${_crate}/Cargo.toml" "${_crate}/Cargo.lock" "${_crate}/src/lib.rs" "${_crate}/src/ffi.rs"
    COMMENT "Building motiva_native.dll (cargo)"
    VERBATIM)
add_custom_target(motiva_native_dll ALL DEPENDS "${MOTIVA_NATIVE_DLL}")
