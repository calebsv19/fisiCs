#include <string.h>
typedef struct { unsigned long a,b,c,d,e,f,g,h,i,j; } Sample;
int main(void) { Sample history[64]={{0}}; return memcmp(history,(Sample[64]){{0}},sizeof history)!=0; }
