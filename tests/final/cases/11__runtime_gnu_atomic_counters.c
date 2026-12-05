#include <stdint.h>
typedef uint64_t Counter;
static Counter counter = UINT64_C(0x8000000000000001);
static int hits[6];
static Counter *object(void) { hits[0]++; return &counter; }
static Counter expected;
static Counter *expectptr(void) { hits[1]++; return &expected; }
static Counter desired(void) { hits[2]++; return 17; }
static int weak(void) { hits[3]++; return 0; }
static int success(void) { hits[4]++; return 4; }
static int failure(void) { hits[5]++; return 2; }
static int widths(void) {
    signed char a=-4; unsigned short b=65530; int c=-12;
    if (sizeof(__atomic_load_n(&a,0)) != 1 ||
        sizeof(__atomic_fetch_add(&b,0,0)) != 2 ||
        sizeof(__atomic_load_n(&c,0)) != sizeof(int)) return 8;
    if (__atomic_fetch_add(&a, 2, 0) != -4 || __atomic_load_n(&a, 2) != -2) return 1;
    if (__atomic_fetch_add(&b, 10, 0) != 65530 || __atomic_load_n(&b, 0) != 4) return 2;
    if (__atomic_fetch_add(&c, -3, 5) != -12 || __atomic_load_n(&c, 5) != -15) return 3;
    unsigned char uc=255, ue=255;
    if (!__atomic_compare_exchange_n(&uc,&ue,2,0,4,2) || uc!=2 || ue!=255) return 4;
    short si=-2, se=-1;
    if (__atomic_compare_exchange_n(&si,&se,3,0,3,0) || se!=-2 || si!=-2) return 5;
    const int k=22;
    if (__atomic_load_n(&k,1)!=22) return 6;
    volatile unsigned long long v=9;
    if (__atomic_fetch_add(&v,1,4)!=9 || __atomic_load_n(&v,5)!=10) return 7;
    return 0;
}
int main(void) {
    if (sizeof(__atomic_load_n(&counter,0)) != sizeof counter) return 1;
    if (__atomic_fetch_add(&counter, 2, 0) != UINT64_C(0x8000000000000001)) return 2;
    if (__atomic_load_n(&counter,2) != UINT64_C(0x8000000000000003)) return 3;
    expected=UINT64_C(0x8000000000000003);
    if (!__atomic_compare_exchange_n(object(),expectptr(),desired(),weak(),success(),failure())) return 4;
    if (counter!=17 || expected!=UINT64_C(0x8000000000000003)) return 5;
    for (int i=0;i<6;i++) if(hits[i]!=1) return 6;
    expected=1;
    if (__atomic_compare_exchange_n(&counter,&expected,8,0,5,5) || expected!=17 || counter!=17) return 7;
    while (!__atomic_compare_exchange_n(&counter,&expected,18,1,4,2)) { }
    if(counter!=18) return 8;
    int w=widths(); return w ? 20+w : 0;
}
