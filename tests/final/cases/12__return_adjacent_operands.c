static double result(int n) {
#if FAULT == 1
    return n 7;
#elif FAULT == 2
    return n .25;
#else
    return n + .25;
#endif
}
int main(void) { return result(7) != 7.25; }
