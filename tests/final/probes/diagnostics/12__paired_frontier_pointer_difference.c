int main(void) {
    int a[2] = {3, 7};
#ifdef REPAIRED
    return ((a + 1) - a) != 1;
#else
    return ((a + 1) - (double *)a) != 1;
#endif
}
