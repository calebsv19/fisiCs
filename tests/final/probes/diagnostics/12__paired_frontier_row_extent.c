int main(void) {
    int a[2] = {3, 7};
#ifdef REPAIRED
    int (*row)[2] = &a;
#else
    int (*row)[3] = &a;
#endif
    return (*row)[0] != 3;
}
