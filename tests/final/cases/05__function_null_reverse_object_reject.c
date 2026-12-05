typedef int (*Callback)(int);
int main(void) { Callback f = 0; int *p = f; return p != 0; }
