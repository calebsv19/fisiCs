typedef int (*Callback)(int);
int main(void) { Callback f = 0; double other(double); f = other; return f != 0; }
