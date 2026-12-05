#include <string.h>
typedef struct { unsigned long x, y; } Pair;
static unsigned long sum(const Pair *p) { return p[0].x+p[0].y+p[1].x+p[1].y; }
static int bump(int *p) { *p += 4; return *p; }
static int by_value(Pair p) { return p.x == 7 && p.y == 8; }
static void disturb(void) { volatile unsigned long pad[128]; for(int i=0;i<128;i++) pad[i]=i; }
int main(void) {
    if (sum((Pair[2]){{1,2},{3,4}}) != 10) return 1;
    Pair *p=(Pair[3]){[1]={5,6},[2]={7,8}};
    disturb();
    if(p[0].x || p[0].y || p[1].x!=5 || p[2].y!=8) return 2;
    p[1].x=19; if(p[1].x!=19) return 3;
    int *q; q=(int[]){3,4,5}; if(bump(q)!=7 || q[2]!=5) return 4;
    const int *r=(const int[]){9,10}; if(r[1]!=10) return 5;
    if(((int[]){12,13})[1]!=13) return 6;
    int (*whole)[3]=&(int[3]){21,22,23}; if((*whole)[2]!=23) return 7;
    if(sizeof((Pair[3]){{0}})!=3*sizeof(Pair)) return 8;
    if(!by_value((Pair){7,8})) return 9;
    return 0;
}
