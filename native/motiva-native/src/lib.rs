//! Optional native library for Motiva. The public surface is the C ABI in
//! [`ffi`], declared for C and C++ in `native/include/motiva_native.h`.
//!
//! New services go in their own safe modules; only `ffi` may use `unsafe`.
#![deny(unsafe_code)]

#[allow(unsafe_code)]
pub mod ffi;
