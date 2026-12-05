int main(void) {
    typedef int Row[2];
#if BAD
    int values[3] = {7, 9, 11};
#else
    Row values = {7, 9};
#endif
#if ALIAS == 2
    typedef Row *RowPtr;
    RowPtr p = (RowPtr){&values};
#elif ALIAS
    Row *p = (Row *){&values};
#else
    int (*p)[2] = (int (*)[2]){&values};
#endif
    return (*p)[1] != 9;
}
