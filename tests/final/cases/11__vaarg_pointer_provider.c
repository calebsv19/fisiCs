#include <stdarg.h>
typedef int *IntPointer;
int read_pointers(int tag, ...) {
    va_list args; va_start(args,tag);
    int *a=va_arg(args,int *);
    const int *b=va_arg(args,const int *);
    unsigned *c=va_arg(args,unsigned *);
    char *d=va_arg(args,char *);
    IntPointer e=va_arg(args,IntPointer);
    int **f=va_arg(args,int **);
    int (*row)[3]=va_arg(args,int (*)[3]);
    int (*fn)(int)=va_arg(args,int (*)(int));
    va_end(args);
    return *a==7 && *b==11 && *c==13 && d[0]=='x' &&
           e==a && *f==a && (*row)[2]==23 && fn(5)==29;
}
