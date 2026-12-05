#ifndef STORAGE
#define STORAGE static
#endif
int main(void) {
#if OVERLONG
    STORAGE const char rows[2][4] = {"a", "abcde"};
#else
    STORAGE const char rows[4][4] = {"AB", "C\0D", "WXYZ", ""};
    static const char expected[] = {'A','B',0,0, 'C',0,'D',0, 'W','X','Y','Z', 0,0,0,0};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            if (rows[i][j] != expected[4*i+j]) return 1;
#endif
    return 0;
}
