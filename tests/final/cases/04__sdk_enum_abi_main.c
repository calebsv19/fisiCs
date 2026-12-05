#include "sdk_enum_abi.h"
int main(void) { struct EnumBox b={7,ABI_ALL}; struct EnumBox r=pass_box(b); return 32*(sizeof(enum WideABI)!=8 || pass_wide(WIDE_ABI)!=WIDE_ABI || widen64(WIDE_ABI)!=0xfffffffffffffffeULL) + (sizeof(b)!=8) + 2*(r.tag!=7) + 4*((long long)r.flag!=4294967295LL) + 8*((long long)pass_flag(ABI_HIGH)!=2147483648LL) + 16*(widen_flag(ABI_ALL)!=4294967295LL); }
