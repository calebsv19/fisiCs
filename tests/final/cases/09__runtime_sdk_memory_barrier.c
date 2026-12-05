int barrier(int *p) { int a=*p; __asm__ __volatile__("" ::: "memory"); return a+*p; }
void ordinary(void) { asm volatile("" ::: "memory"); asm(""); }
int main(void) { int n=7; ordinary(); return barrier(&n)!=14; }
