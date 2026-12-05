int adjusted(int n);
int doubled(int n);

#if FAULT_MASK & 1
#line 101 "logic_primary.c"
int adjusted(int n) { return n ? n+1 ; }
#else
#line 101 "logic_primary.c"
int adjusted(int n) { return n ? n+1 : 3; }
#endif
