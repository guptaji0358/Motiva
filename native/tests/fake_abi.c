/* Test double: a library whose ABI version the bridge must refuse. */
#include <stdint.h>

__declspec(dllexport) uint32_t mn_abi_version(void) { return 999u; }
