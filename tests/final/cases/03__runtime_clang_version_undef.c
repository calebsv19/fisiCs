#include <string.h>
#ifndef __clang_version__
#error expected default version
#endif
#undef __clang_version__
#ifdef __clang_version__
#error undef did not remove builtin
#endif
#define __clang_version__ "source supplied"
int main(void) { return strcmp("clang " __clang_version__, "clang source supplied") != 0; }
