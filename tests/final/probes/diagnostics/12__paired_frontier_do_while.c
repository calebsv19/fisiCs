int main(void) {
    int n = 0;
#ifdef REPAIRED
    do { ++n; } while (n < 3);
#else
    do { ++n; } while (n < 3];
#endif
    return n != 3;
}
