#include <stdint.h>
typedef struct { uint32_t x; uint64_t y; } Pair;
void store_args(int marker,...);
uint64_t read_arg(int marker,...);
