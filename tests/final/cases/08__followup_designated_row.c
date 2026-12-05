#ifndef STORAGE
#define STORAGE static
#endif
int main(void) {
#if BAD
    STORAGE const char rows[3][3] = {[2] = "abcd"};
#else
    STORAGE const char rows[3][3] = {[2] = "abc", [0] = "X"};
    if (rows[0][1] || rows[1][0] || rows[2][2] != 'c') return 1;
#endif
    return 0;
}
