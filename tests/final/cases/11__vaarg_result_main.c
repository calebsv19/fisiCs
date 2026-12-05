#include "11__vaarg_result.h"
int main(void){uint8_t bytes[3]={17,0,29};uint32_t u=0;uint64_t big=0;int a[2]={71,0},b[2]={73,0};Pair pair={79,0};
 store_args(0,&bytes[1],&u,&big,a,&pair,&b);
 if(bytes[0]!=17||bytes[1]!=255||bytes[2]!=29)return 1;
 if(u!=UINT32_C(3161060342)||big!=UINT64_C(0xfedcba9876543210))return 2;
 if(a[0]!=71||a[1]!=-123456)return 3;
 if(b[0]!=73||b[1]!=4096)return 6;
 if(pair.x!=79||pair.y!=UINT64_C(0x123456789abcdef0))return 4;
 if(read_arg(0,(const uint64_t *)&big)!=big)return 5;return 0;}
