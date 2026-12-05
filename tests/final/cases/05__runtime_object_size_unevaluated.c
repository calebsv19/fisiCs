#include <stddef.h>
static int calls;
static char data[4][64];
static char *effect(void) { ++calls; return data[0]; }
int main(void) {
 unsigned long i=1;
 size_t a=__builtin_object_size(data[i++],0);
 size_t b=__builtin_object_size(effect(),1);
 if(i!=1 || calls!=0 || a!=(size_t)-1 || b!=(size_t)-1) return 1;
 data[i++][0]='x';
 return i!=2 || data[1][0]!='x';
}
