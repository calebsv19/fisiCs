#include <stdio.h>
#include <string.h>
#include <stddef.h>
struct S { char a[4][64]; size_t n; };
int main(void) {
 struct S s={.a={"a","b"},.n=2};size_t i=0;
 memmove(s.a+i,s.a+i+1,(--s.n-i)*64);
 printf("n=%zu a=%s\n",s.n,s.a[0]);
 char (*p)[64]=s.a; snprintf(p[s.n++],64,"%s","c");
 printf("n=%zu a=%s b=%s\n",s.n,s.a[0],s.a[1]);
 return s.n!=2 || strcmp(s.a[0],"b") || strcmp(s.a[1],"c");
}
