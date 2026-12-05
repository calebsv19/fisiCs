typedef int (*Callback)(int);
int main(void) { Callback f = 0; void *p = 0; f = p; return f != 0; }
