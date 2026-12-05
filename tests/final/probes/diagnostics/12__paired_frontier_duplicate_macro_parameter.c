#ifdef REPAIRED
#define FIRST(a, b) a
#else
#define FIRST(a, a) a
#endif
int main(void) { return FIRST(7, 3) != 7; }
