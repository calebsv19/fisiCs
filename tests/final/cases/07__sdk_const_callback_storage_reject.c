int f(int x) { return x; } void bad(void) { int (*const p)(int)=f; void *v=&p; }
