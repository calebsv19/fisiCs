void f(void) { struct Outer { struct Hidden { int x; } h; }; }
int main(void) { struct Hidden h = {7}; return h.x; }
