#ifdef REPAIRED
#define GLUE(a, b) a ## b
#else
#define GLUE(a, b) a ##
#endif
int main(void) { int item = 7; return GLUE(it, em) != 7; }
