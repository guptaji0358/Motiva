//! C ABI boundary. Keep in step with `native/include/motiva_native.h` and bump
//! [`MN_ABI_VERSION`] (both sides) on any incompatible change.
//!
//! Rules: every pointer is checked for null, buffers are borrowed for the call
//! only, nothing allocated here is handed to the caller, and no panic leaves
//! this module.

use std::panic::{catch_unwind, UnwindSafe};

pub const MN_ABI_VERSION: u32 = 1;

pub const MN_OK: i32 = 0;
pub const MN_ERR_NULL: i32 = -1;
pub const MN_ERR_BUFFER_TOO_SMALL: i32 = -2;
pub const MN_ERR_INVALID: i32 = -3;
pub const MN_ERR_PANIC: i32 = -4;

/// Runs `body`, turning a panic into `MN_ERR_PANIC`.
fn guard(body: impl FnOnce() -> i32 + UnwindSafe) -> i32 {
    catch_unwind(body).unwrap_or(MN_ERR_PANIC)
}

#[no_mangle]
pub extern "C" fn mn_abi_version() -> u32 {
    MN_ABI_VERSION
}

/// Copies the NUL-terminated library version into `buffer`.
///
/// # Safety
/// `buffer` must be null or point to `capacity` writable bytes. `required` must
/// be null or point to a writable `usize`.
#[no_mangle]
pub unsafe extern "C" fn mn_version(buffer: *mut u8, capacity: usize, required: *mut usize) -> i32 {
    guard(|| {
        let version = env!("CARGO_PKG_VERSION").as_bytes();
        let needed = version.len() + 1;
        if !required.is_null() {
            // SAFETY: non-null, writable per the caller contract.
            unsafe { required.write(needed) };
        }
        if buffer.is_null() {
            return MN_ERR_NULL;
        }
        if capacity < needed {
            return MN_ERR_BUFFER_TOO_SMALL;
        }
        // SAFETY: `buffer` has at least `needed` writable bytes (checked above)
        // and cannot overlap the static version string.
        unsafe {
            std::ptr::copy_nonoverlapping(version.as_ptr(), buffer, version.len());
            buffer.add(version.len()).write(0);
        }
        MN_OK
    })
}

/// Adds up `length` bytes. It exists to prove buffer exchange across the
/// boundary; no Motiva feature depends on the result.
///
/// # Safety
/// `data` must point to `length` readable bytes (it may be null only when
/// `length` is 0). `sum` must be null or point to a writable `u64`.
#[no_mangle]
pub unsafe extern "C" fn mn_sum_bytes(data: *const u8, length: usize, sum: *mut u64) -> i32 {
    guard(|| {
        if sum.is_null() || (data.is_null() && length != 0) {
            return MN_ERR_NULL;
        }
        if length > isize::MAX as usize {
            return MN_ERR_INVALID;
        }
        let bytes: &[u8] = if length == 0 {
            &[]
        } else {
            // SAFETY: non-null, `length` readable bytes per the caller contract,
            // and the size limit was checked above.
            unsafe { std::slice::from_raw_parts(data, length) }
        };
        let total = bytes.iter().map(|&b| u64::from(b)).sum();
        // SAFETY: non-null, writable per the caller contract.
        unsafe { sum.write(total) };
        MN_OK
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::ptr;

    #[test]
    fn panic_becomes_status() {
        assert_eq!(guard(|| panic!("expected by this test")), MN_ERR_PANIC);
    }

    #[test]
    fn version_reports_size_and_never_overruns() {
        let mut needed = 0;
        let mut buffer = [0xAAu8; 32];
        unsafe {
            assert_eq!(mn_version(ptr::null_mut(), 0, &mut needed), MN_ERR_NULL);
            assert!(needed > 1 && needed < buffer.len());
            assert_eq!(
                mn_version(buffer.as_mut_ptr(), needed - 1, ptr::null_mut()),
                MN_ERR_BUFFER_TOO_SMALL
            );
            assert_eq!(buffer[0], 0xAA);
            assert_eq!(
                mn_version(buffer.as_mut_ptr(), needed, ptr::null_mut()),
                MN_OK
            );
        }
        assert_eq!(&buffer[..needed - 1], env!("CARGO_PKG_VERSION").as_bytes());
        assert_eq!(buffer[needed - 1], 0);
        assert_eq!(buffer[needed], 0xAA);
    }

    #[test]
    fn sum_checks_arguments() {
        let data = [1u8, 2, 3, 250];
        let mut sum = 7;
        unsafe {
            assert_eq!(mn_sum_bytes(data.as_ptr(), data.len(), &mut sum), MN_OK);
            assert_eq!(sum, 256);
            assert_eq!(mn_sum_bytes(ptr::null(), 0, &mut sum), MN_OK);
            assert_eq!(sum, 0);
            assert_eq!(mn_sum_bytes(ptr::null(), 1, &mut sum), MN_ERR_NULL);
            assert_eq!(mn_sum_bytes(data.as_ptr(), 1, ptr::null_mut()), MN_ERR_NULL);
            assert_eq!(
                mn_sum_bytes(data.as_ptr(), usize::MAX, &mut sum),
                MN_ERR_INVALID
            );
        }
    }
}
