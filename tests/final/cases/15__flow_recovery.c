/* A malformed controlling expression must leave the following declaration visible. */
#if BROKEN
#define LIMIT n +
#else
#define LIMIT n
#endif
int main(void) {
    int n = 2;
    int sum = 0;
#line 200 "control.c"
#if FORM == 1
    while (LIMIT) { sum += n; --n; }
#elif FORM == 2
    if (LIMIT) { sum = 3; } else { sum = 8; }
#elif FORM == 3
    switch (LIMIT) { case 2: sum = 3; break; default: sum = 9; }
#elif FORM == 4
    do { sum += n; --n; } while (LIMIT);
#elif FORM == 5
    for (; LIMIT; --n) { sum += n; }
#else
    sum = (LIMIT) ? 3 : 8;
#endif
#line 410 "following.c"
#if FOLLOWUP
    int after = no_such_value;
#else
    int after = sum;
#endif
    return after != 3;
}
