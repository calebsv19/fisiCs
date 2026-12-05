#include <stdint.h>
static int64_t scaled(int32_t x,uint32_t n,uint32_t d){return (int64_t)x*n/d;}
int main(void){
 if(scaled(-100,192,1000)!=-19||scaled(100,192,1000)!=19)return 1;
 int64_t x=-100;uint32_t u=192,d=1000;
 if((x*u)%d!=-200)return 2;
 if(!((x*u)<0)||((x*u)>0))return 3;
 double f;f=x*u;if(f!=-19200)return 4;
 int64_t r=(x*u)+1;if(r!=-19199)return 5;
 uint8_t a=200,b=100;if((a-b)/-2!=-50)return 6;
 uint32_t same=UINT32_C(0x80000000);int32_t one=1;
 if((same+one)/2!=UINT32_C(1073741824))return 7;
 uint64_t wide=UINT64_C(0x8000000000000000);int64_t negative=-1;
 if((wide+negative)/2!=UINT64_C(0x3fffffffffffffff))return 8;
 if(scaled(-50000,256,100000)!=-128)return 9;
 return 0;}
