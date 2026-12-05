#include "11__vaarg_result.h"
#include <stdarg.h>
void store_args(int marker,...) { va_list ap;va_start(ap,marker);
 *va_arg(ap,uint8_t *)=255;
 *va_arg(ap,uint32_t *)=UINT32_C(3161060342);
 *va_arg(ap,uint64_t *)=UINT64_C(0xfedcba9876543210);
 va_arg(ap,int *)[1]=-123456;
 va_arg(ap,Pair *)->y=UINT64_C(0x123456789abcdef0);
 (*va_arg(ap,int (*)[2]))[1]=4096;
 va_end(ap);
}
uint64_t read_arg(int marker,...) {va_list ap;va_start(ap,marker);uint64_t n=*va_arg(ap,const uint64_t *);va_end(ap);return n;}
