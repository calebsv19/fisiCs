int main(void) {
    int n = 3, calls = 0;
    for (; ++calls, n; --n) {}
    return calls != 4;
}
