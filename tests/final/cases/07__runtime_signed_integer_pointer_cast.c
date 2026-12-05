/* Target-compatible signed/unsigned pointer representations; never dereference fabricated pointers. */
#include <stdint.h>
static void *global_negative = (void *)-1;
static void *global_unsigned = (void *)0xffffffffu;
static void *signed_arg(int value) { return (void *)value; }
static void *unsigned_arg(unsigned value) { return (void *)value; }
int main(void) {
 volatile int negative = -2;
 volatile unsigned positive = 0xffffffffu;
 signed char byte = -3;
 unsigned char ubyte = 253;
 if ((uintptr_t)(void *)-1 != UINTPTR_MAX) return 1;
 if ((uintptr_t)signed_arg(negative) != UINTPTR_MAX-1) return 2;
 if ((uintptr_t)unsigned_arg(positive) != (uintptr_t)0xffffffffu) return 3;
 if ((uintptr_t)(void *)byte != UINTPTR_MAX-2) return 4;
 if ((uintptr_t)(void *)ubyte != 253) return 5;
 if (global_negative != (void *)-1) return 6;
 if ((uintptr_t)global_unsigned != (uintptr_t)0xffffffffu) return 7;
 if ((void *)0 != 0 || (uintptr_t)(void *)42 != 42) return 8;
 return 0;
}
