typedef int (*Callback)(int);
int main(void) { Callback f = 0; f = (int *)0; return f != 0; }
