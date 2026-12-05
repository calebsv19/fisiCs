int adjusted(int n);
int doubled(int n);

#if FAULT_MASK & 2
#line 201 "logic_secondary.c"
int doubled(int n) { return n*missing_factor; }
#else
#line 201 "logic_secondary.c"
int doubled(int n) { return n*2; }
#endif
