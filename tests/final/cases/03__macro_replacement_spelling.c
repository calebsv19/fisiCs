#line 100 "definition.c"
#define ADD_ONE(x) ((x) + 1)
#line 800 "caller.c"
int main(void) { return ADD_ONE(2) != 3; }
