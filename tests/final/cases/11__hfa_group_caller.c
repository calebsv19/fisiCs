#include "11__hfa_group.h"
int main(void){V3 a={1,2,3},b={4,5,6},c={7,8,9},out={0};
 if(check3(a,b,c,10,11,-1,&out)||out.x!=7||out.y!=8||out.z!=9)return 1;
 Check fn=getcheck();if(fn(a,b,c,10,11,-1,&out))return 2;
 out=return3(a);if(out.x!=1||out.y!=4||out.z!=3)return 3;
 D4 x={{1,2,3,4}},y={{5,6,7,8}},z={{9,10,11,12}};
 D4 result=check4(x,y,z,13);if(result.v[0]!=31||result.v[1]!=10||result.v[2]!=11||result.v[3]!=12)return 4;
 Nested na={{1,2},3},nb={{4,5},6},nc={{7,8},9};Nested nr=checknested(na,nb,nc,10);
 if(nr.xy.x!=25||nr.xy.y!=8||nr.z!=9)return 5;
 Mixed m={2,3};Mixed mr=checkmixed(m,4);if(mr.x!=3||mr.n!=7)return 6;
 union { _Complex double z; double lane[2]; } ca, cb, cr;
 ca.lane[0]=0.5;ca.lane[1]=3;cb.lane[0]=-1.25;cb.lane[1]=2.5;
 cr.z=checkcomplex(ca.z,cb.z);
 if(cr.lane[0]!=-1.75||cr.lane[1]!=5.5)return 7;
 ComplexCheck cf=getcomplex();cr.z=cf(ca.z,cb.z);
 if(cr.lane[0]!=-1.75||cr.lane[1]!=5.5)return 8;
 return 0;}
