struct Value { int n; };
int main(void) {
    struct Value v = {3};
#ifdef REPAIRED
    return v.n != 3;
#else
    return v.2 != 3;
#endif
}
