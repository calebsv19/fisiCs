struct Pair {
    int a;
#ifdef REPAIRED
    int b;
#else
    int a;
#endif
};
int main(void) { return 0; }
