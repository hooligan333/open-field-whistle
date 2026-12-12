// whistle: the fixed-width types of the core.
// The pack has no <stdint.h>: the types are made here. A host build may define WH_HOST_STDINT to take them from the
// library instead (the tests do).
#pragma once

#ifdef WH_HOST_STDINT
#include <stdint.h>
#else
typedef signed char int8_t;
typedef unsigned char uint8_t;
typedef short int16_t;
typedef unsigned short uint16_t;
typedef int int32_t;
typedef unsigned int uint32_t;
#endif

static_assert(sizeof(int16_t) == 2 && sizeof(uint16_t) == 2, "16-bit types");
static_assert(sizeof(int32_t) == 4 && sizeof(uint32_t) == 4, "32-bit types");
// The core relies on the right shift of a negative int32_t being arithmetic (it rounds towards minus infinity).
// GCC on the host and on the Blackfin does this; the build stops here if a compiler does not.
static_assert((-7 >> 1) == -4 && ((int32_t)-0x40000000 >> 29) == -2, "arithmetic right shift");
