#ifdef REPAIRED
#define SPELL(arg) #arg
#else
#define SPELL(arg) #other
#endif
int main(void) { return SPELL(x)[0] != 'x'; }
