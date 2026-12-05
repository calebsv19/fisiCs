static int trail;
static int mark(int n) { trail = 10 * trail + n; return n; }
static void touch(void) { mark(1); }
#if FORM == 1
static int value(void) { return mark(1), mark(2), mark(3); }
#elif FORM == 2
static int value(void) { return (touch(), mark(2), 3); }
#elif FORM == 3
static double value(void) { return mark(1), 3.5; }
#elif FORM == 4
static int object = 3;
static int *value(void) { return mark(1), &object; }
#elif FORM == 5
struct Result { int digit; };
static struct Result value(void) {
    struct Result r = {3};
    return mark(1), r;
}
#else
static int value(void) { return (mark(1), (mark(2), mark(3))); }
#endif
int main(void) {
#if FORM == 2
    if (value() != 3 || trail != 12) return 2;
#elif FORM == 3
    if (value() != 3.5 || trail != 1) return 3;
#elif FORM == 4
    if (*value() != 3 || trail != 1) return 4;
#elif FORM == 5
    struct Result r = value();
    if (r.digit != 3 || trail != 1) return 5;
#else
    if (value() != 3 || trail != 123) return 1;
#endif
    return 0;
}
