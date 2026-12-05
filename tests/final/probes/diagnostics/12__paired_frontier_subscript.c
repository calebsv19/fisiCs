int main(void) {
    int a[2] = {3, 7};
#ifdef REPAIRED
    return a[1] != 7;
#else
    return a[1.0] != 7;
#endif
}
