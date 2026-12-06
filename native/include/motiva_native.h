/* C ABI of the optional Rust library (motiva_native.dll).
 * Implementation: native/motiva-native/src/ffi.rs - keep both in step and bump
 * MN_ABI_VERSION on both sides for any incompatible change.
 *
 * Rules
 *  - Call mn_abi_version() first; use nothing else if it differs from
 *    MN_ABI_VERSION.
 *  - Functions returning int32_t return an MN_* status.
 *  - Buffers are pointer + length, borrowed for the call only. The caller owns
 *    all memory; the library hands out none.
 *  - Null pointers are rejected. A wrong (too large) length cannot be detected.
 *  - Every function here may be called from any thread. No callbacks.
 *  - Rust panics are returned as MN_ERR_PANIC, never propagated.
 */
#ifndef MOTIVA_NATIVE_H
#define MOTIVA_NATIVE_H

#include <stddef.h>
#include <stdint.h>

#define MN_ABI_VERSION 1u

#define MN_OK 0
#define MN_ERR_NULL (-1)
#define MN_ERR_BUFFER_TOO_SMALL (-2)
#define MN_ERR_INVALID (-3)
#define MN_ERR_PANIC (-4)

#ifdef __cplusplus
extern "C" {
#endif

uint32_t mn_abi_version(void);

/* Copies the NUL-terminated library version into buffer. If required is not
 * null it receives the needed size, including the NUL, even on failure. */
int32_t mn_version(uint8_t* buffer, size_t capacity, size_t* required);

/* Sum of length bytes (self-check of buffer exchange). data may be null only
 * when length is 0. */
int32_t mn_sum_bytes(const uint8_t* data, size_t length, uint64_t* sum);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* MOTIVA_NATIVE_H */
