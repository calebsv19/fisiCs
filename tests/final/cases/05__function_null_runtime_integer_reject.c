typedef int (*Callback)(int);
int main(void) { Callback f = 0; int n = 0; f = n; return f != 0; }
