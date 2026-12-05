#include <stdarg.h>
void f(int n,...) { va_list ap; va_start(ap,n); (void)va_arg(ap,int *named); va_end(ap); }
