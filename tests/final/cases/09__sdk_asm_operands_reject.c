void f(int x) { asm volatile("" : : "r"(x) : "memory"); }
