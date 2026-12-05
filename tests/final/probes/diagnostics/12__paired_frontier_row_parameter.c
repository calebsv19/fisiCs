static int last(int (*row)[2]) { return (*row)[1]; }
int main(void) {
    int a[2] = {3, 7};
#ifdef REPAIRED
    return last(&a) != 7;
#else
    return last(a) != 7;
#endif
}
