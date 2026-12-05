int main(void) {
#ifdef REPAIRED
    int a[2];
#else
    int a[-2];
#endif
    return sizeof a != 2 * sizeof(int);
}
