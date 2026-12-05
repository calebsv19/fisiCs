#define COUNT(_0,_1,_2,N,...) N
#define STD(x,...) COUNT(x , ##__VA_ARGS__,3,2,1)
#define NAMED(x,tail...) COUNT(x , ##tail,3,2,1)
#define ONLY(...) COUNT(0 , ##__VA_ARGS__,3,2,1)
#define EMPTY
#define VALUE 7
#define VALUES(first,...) (int[]){first , ##__VA_ARGS__}
int main(void) {
    if (STD(0)!=1 || STD(0,)!=2 || STD(0,EMPTY)!=2 || STD(0,1,2)!=3) return 1;
    if (NAMED(0)!=1 || NAMED(0,)!=2 || NAMED(0,EMPTY)!=2) return 2;
    if (ONLY()!=2) return 3;
    if (VALUES(1,VALUE)[1]!=7 || VALUES(1)[0]!=1) return 4;
    return 0;
}
