int main(void) {
    int rows[2][2];
    int (*p)[2] = rows;
#ifdef WRONG_EXTENT
    int (*q)[3] = (int (*)[3])rows;
    return (p + 1) - q;
#elif defined(WRONG_SIGN)
    return rows[0] - (unsigned int *)rows[0];
#else
    const int *first = rows[0];
    return (p + 1) - rows != 1 || &rows[0][1] - first != 1;
#endif
}
