#include <stdint.h>
#include <string.h>
typedef uint32_t Word;
typedef Word Alias;
struct Output { double number; uint64_t wide; };
static double via_pointer(Alias v) { double x; double *p=&x; *p=v; return x; }
int main(void) {
 uint32_t u=UINT32_C(3161060342); double d; d=u;
 if(d!=3161060342.0 || via_pointer(u)!=3161060342.0) return 1;
 struct Output out={0}; out.number=u; out.wide=u;
 if(out.number!=3161060342.0 || out.wide!=UINT64_C(3161060342))return 2;
 uint8_t a=255; uint16_t b=65535; uint64_t big=UINT64_C(9223372036854775808);
 d=a;if(d!=255)return 3;d=b;if(d!=65535)return 4;d=big;if(d!=9223372036854775808.0)return 5;
 int8_t sa=-1;int32_t si=-123456;int64_t wide;
 d=sa;if(d!=-1)return 6;d=si;if(d!=-123456)return 7;wide=si;if(wide!=-123456)return 8;
 float f;f=u;if(f!=3161060342.0f)return 9;
 double values[2]={0};values[1]=u;if(values[1]!=3161060342.0)return 10;
 Alias copied;memcpy(&copied,&u,sizeof(u));d=copied;if(d!=3161060342.0)return 11;
 uint64_t widened;widened=(u);if(widened!=UINT64_C(3161060342))return 12;
 d=(1?u:0u);if(d!=3161060342.0)return 13;
 int count=2;count+=3;if(count!=5)return 14;
 return 0;
}
