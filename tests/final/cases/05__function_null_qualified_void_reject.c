typedef int (*Callback)(int);
int main(void) { Callback f = 0; f = (const void *)0; return f != 0; }
