/* FFI boundary check from plain C: proves motiva_native.h compiles as C and the
 * DLL honours its argument rules. Usage: NativeAbiCheck <motiva_native.dll> */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "motiva_native.h"

static int failures = 0;

#define CHECK(condition)                                           \
    do {                                                           \
        if (!(condition)) {                                        \
            printf("FAIL line %d: %s\n", __LINE__, #condition);    \
            ++failures;                                            \
        }                                                          \
    } while (0)

/* The declared prototype gives the pointer type, so a signature drift between
 * header and caller is a compile error. */
#define RESOLVE(name) \
    __typeof__(&name) p_##name = (__typeof__(&name))(void (*)(void))GetProcAddress(library, #name)

int main(int argc, char** argv) {
    if (argc != 2) {
        printf("usage: %s <motiva_native.dll>\n", argv[0]);
        return 2;
    }
    HMODULE library = LoadLibraryA(argv[1]);
    if (!library) {
        printf("cannot load %s (error %lu)\n", argv[1], GetLastError());
        return 2;
    }
    RESOLVE(mn_abi_version);
    RESOLVE(mn_version);
    RESOLVE(mn_sum_bytes);
    if (!p_mn_abi_version || !p_mn_version || !p_mn_sum_bytes) {
        printf("missing export\n");
        return 2;
    }

    CHECK(p_mn_abi_version() == MN_ABI_VERSION);

    size_t needed = 0;
    uint8_t text[32];
    CHECK(p_mn_version(NULL, 0, &needed) == MN_ERR_NULL);
    CHECK(needed > 1 && needed < sizeof text);
    memset(text, 0xAA, sizeof text);
    CHECK(p_mn_version(text, needed - 1, NULL) == MN_ERR_BUFFER_TOO_SMALL);
    CHECK(text[0] == 0xAA);
    CHECK(p_mn_version(text, needed, NULL) == MN_OK);
    CHECK(strlen((const char*)text) + 1 == needed);
    CHECK(text[needed] == 0xAA);

    const uint8_t data[] = {1, 2, 3, 250};
    uint64_t sum = 7;
    CHECK(p_mn_sum_bytes(data, sizeof data, &sum) == MN_OK && sum == 256);
    CHECK(p_mn_sum_bytes(NULL, 0, &sum) == MN_OK && sum == 0);
    CHECK(p_mn_sum_bytes(NULL, 4, &sum) == MN_ERR_NULL);
    CHECK(p_mn_sum_bytes(data, 4, NULL) == MN_ERR_NULL);
    CHECK(p_mn_sum_bytes(data, SIZE_MAX, &sum) == MN_ERR_INVALID);

    printf("%s (%d failure(s))\n", failures ? "FAILED" : "PASSED", failures);
    return failures ? 1 : 0;
}
