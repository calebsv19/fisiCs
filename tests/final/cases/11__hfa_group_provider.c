#include "11__hfa_group.h"
int check3(V3 a,V3 b,V3 c,double d,double e,int k,V3*out){int bad=(a.x!=1||a.y!=2||a.z!=3)?1:0;bad|=(b.x!=4||b.y!=5||b.z!=6)?2:0;bad|=(c.x!=7||c.y!=8||c.z!=9)?4:0;bad|=(d!=10||e!=11)?8:0;bad|=k!=-1?16:0;*out=c;return bad;}
Check getcheck(void){return check3;}
V3 return3(V3 a){a.y+=2;return a;}
D4 check4(D4 a,D4 b,D4 c,double d){c.v[0]+=a.v[1]+b.v[2]+d;return c;}
Nested checknested(Nested a,Nested b,Nested c,float d){c.xy.x+=a.xy.y+b.z+d;return c;}
Mixed checkmixed(Mixed a,int n){a.n+=n;a.x+=1;return a;}
/* ABI packing must not change the type used by local complex arithmetic. */
_Complex double checkcomplex(_Complex double a, _Complex double b) {
    return a + b - (_Complex double)1.0;
}
ComplexCheck getcomplex(void) { return checkcomplex; }
