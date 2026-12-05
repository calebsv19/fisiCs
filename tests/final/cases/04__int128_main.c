#include "04__int128_math.h"
#include <stddef.h>
int main(void) {
    __int128 unsigned reordered = (U128)1<<100;
    const unsigned __int128 qualified = reordered;
    U128 high=(U128)1<<127, max=~(U128)0;
    S128 negative=-((S128)1<<100);
    struct WideBox box={3,high,5};
    if(sizeof(struct WideBox)!=48 || offsetof(struct WideBox,value)!=16 || offsetof(struct WideBox,tail)!=32 || read_box(&box)!=high+8) return 8;
    if(sizeof(U128)!=16 || sizeof(S128)!=16 || _Alignof(U128)!=16) return 1;
    if(qualified != (U128)1<<100 || !(high>0) || !(negative<0)) return 2;
    if((unsigned long long)(high|37)!=37 || (U128)(S128)-1!=max) return 3;
    if((high>>127)!=1 || (max+1)!=0 || wide_mul((U128)1<<80,(U128)1<<20)!=((U128)1<<100)) return 4;
    if(wide_mul(max,2)!=max-1 || signed_div(negative,((S128)1<<40))!=-((S128)1<<60)) return 5;
    if(signed_shift(negative,40)!=-((S128)1<<60) || (negative/3)*3+negative%3!=negative) return 6;
    if(crowded(1,2,3,4,5,6,7,high,123)!=high+151) return 7;
    if (wide_ceil(((U128)65536ULL<<64)|0ULL,1099511627776ULL) != (((U128)0ULL<<64)|1099511627776ULL)) return 10;
    if (wide_ceil(((U128)9223372036854775808ULL<<64)|12345ULL,123456789ULL) != (((U128)74709314178ULL<<64)|6981042422674017051ULL)) return 11;
    if (wide_ceil(((U128)18446744073709551615ULL<<64)|18446744073709551615ULL,1ULL) != (((U128)18446744073709551615ULL<<64)|18446744073709551615ULL)) return 12;
    if (wide_ceil(((U128)18446744073709551615ULL<<64)|18446744073709551359ULL,257ULL) != (((U128)71777214294589695ULL<<64)|71777214294589695ULL)) return 13;
    if (wide_ceil(((U128)68719476735ULL<<64)|18446744073709551615ULL,19ULL) != (((U128)3616814565ULL<<64)|970881267037344822ULL)) return 14;
    if (wide_ceil(((U128)1ULL<<64)|1ULL,18446744073709551615ULL) != (((U128)0ULL<<64)|2ULL)) return 15;
    if (wide_ceil(((U128)9223372036854775807ULL<<64)|18446744073709551615ULL,9223372036854775808ULL) != (((U128)1ULL<<64)|0ULL)) return 16;
    if (wide_ceil(((U128)0ULL<<64)|0ULL,37ULL) != (((U128)0ULL<<64)|0ULL)) return 17;
    if (wide_ceil(((U128)0ULL<<64)|36ULL,37ULL) != (((U128)0ULL<<64)|1ULL)) return 18;
    if (wide_ceil(((U128)0ULL<<64)|37ULL,37ULL) != (((U128)0ULL<<64)|1ULL)) return 19;
    if (wide_ceil(((U128)0ULL<<64)|38ULL,37ULL) != (((U128)0ULL<<64)|2ULL)) return 20;
    return 0;
}
