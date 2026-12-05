int adjusted(int n);
int doubled(int n);

#if FAULT_MASK & 4
#line 301 "logic_entry.c"
int main(void) { return adjusted(doubled(3), 1) != 7; }
#else
#line 301 "logic_entry.c"
int main(void) { return adjusted(doubled(3)) != 7; }
#endif
