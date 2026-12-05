#if FAULT == 1
#define UNUSED(arg) #other
#elif FAULT == 2
#define UNUSED(a,b) a ##
#elif FAULT == 3
#define UNUSED(a,a) a
#endif
int main(void) { return 0; }
