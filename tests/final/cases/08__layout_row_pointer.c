int main(void) {
    int row[2] = {7, 11};
#if FORM == 1
    int (*p)[2] = &row;
#elif FORM == 2
    int (*p)[2] = (int (*)[2]){&row};
#elif FORM == 3
    typedef int Row[2];
    Row *p = (Row *){&row};
#else
    int (*p)[3] = (int (*)[2]){&row};
#endif
    if (p != &row || (*p)[0] != 7 || (*p)[1] != 11) return 1;
    (*p)[1] = 29;
    return row[1] != 29;
}
