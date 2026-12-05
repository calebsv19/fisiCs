#if BROKEN
#define LIMIT n +
#else
#define LIMIT n
#endif
int main(void) {
    int n = 2;
    int sum = 0;
#line 220 "unbraced.c"
#if FORM == 1
    while (LIMIT) sum += n--;
#elif FORM == 2
    if (LIMIT) sum = 3; else sum = 9;
#elif FORM == 3
    for (; LIMIT; --n) sum += n;
#elif FORM == 4
    do sum += n--; while (LIMIT);
#elif FORM == 5
    while (LIMIT) if (--n) sum = 3; else break;
#else
    for (; LIMIT; --n) if (n == 2) continue; else sum = 3;
#endif
#line 410 "following.c"
#if FOLLOWUP
    int after = no_such_value;
#else
    int after = sum;
#endif
    return after != 3;
}
