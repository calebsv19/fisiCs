static int valid(const char *s) {
    if (!s) return 0;
    for (unsigned i = 0; ; ++i) {
        if (!s[i]) return i > 0;
        if (i >= 32) return 0;
    }
}
static int steps(void) {
    int i, sum = 0;
    for (i = 0; ; ++i, sum += 2) {
        if (i < 3) continue;
        for (int j = 0; j < 2; ++j) { break; }
        switch (i) { case 3: break; default: return -1; }
        return sum;
    }
}
static int absent_init(void) {
    int i = 0;
    for (; ; ++i) { if (i == 2) return i; }
}
static int all_return(void) {
    for (int i = 0; ; ++i) { return i + 7; }
}
int forever(void) { for (unsigned i = 0; ; ++i) {} }
int main(void) {
    if (valid("yes") != 1 || valid("") != 0 || valid((void *)0) != 0) return 1;
    if (valid("abcdefghijklmnopqrstuvwxyz0123456789") != 0) return 2;
    if (steps() != 6 || absent_init() != 2 || all_return() != 7) return 3;
    return 0;
}
