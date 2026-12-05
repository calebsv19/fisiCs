#include "04__int128_math.h"
U128 wide_mul(U128 a,U128 b) { return a*b; }
U128 wide_ceil(U128 n,unsigned long long d) { return (n+d-1)/d; }
S128 signed_div(S128 a,S128 b) { return a/b; }
S128 signed_shift(S128 a,unsigned n) { return a>>n; }
U128 crowded(unsigned long long a,unsigned long long b,unsigned long long c,unsigned long long d,unsigned long long e,unsigned long long f,unsigned long long g,U128 x,U128 y) { return a+b+c+d+e+f+g+x+y; }
U128 read_box(const struct WideBox *p) { return p->value+p->tag+p->tail; }
