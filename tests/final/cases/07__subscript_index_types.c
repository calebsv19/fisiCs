int main(void) {
    int a[2] = {3, 7};
#if FAULT == 1
    return a[1.0f];
#elif FAULT == 2
    return a[1.0];
#elif FAULT == 3
    return a[a];
#elif FAULT == 4
    int (*row)[2] = &a;
    return row[0.0][1];
#else
    enum { one = 1 };
    return one[a] != 7 || a[(unsigned char)1] != 7 || a[(int)1.5] != 7;
#endif
}
