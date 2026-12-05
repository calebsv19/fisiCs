#ifndef INT128_MATH_H
#define INT128_MATH_H
typedef unsigned __int128 U128;
typedef signed __int128 S128;
U128 wide_mul(U128,U128);
U128 wide_ceil(U128,unsigned long long);
S128 signed_div(S128,S128);
S128 signed_shift(S128,unsigned);
U128 crowded(unsigned long long,unsigned long long,unsigned long long,unsigned long long,unsigned long long,unsigned long long,unsigned long long,U128,U128);
struct WideBox { char tag; U128 value; char tail; };
U128 read_box(const struct WideBox *);
#endif
