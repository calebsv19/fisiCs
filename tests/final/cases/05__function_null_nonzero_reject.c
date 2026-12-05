typedef int (*Callback)(int);
int main(void) { Callback f = 0; f = (void *)1; return f != 0; }
