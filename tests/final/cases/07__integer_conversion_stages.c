#include <stdio.h>

/* Instantiate the same expression with literals for constant contexts and
   volatile inputs for runtime lowering. Each case label is either 0 or 1. */
#define WIDE(x, c) (!!(x))
#define MIXED(x, c) (((c) ? (x) : 0U) < 0)
#define REVERSE(x, c) (((c) ? 0U : (x)) < 0)
#define NARROW(x, c) (((unsigned char)(x) - 2) < 0)
#define RANK(x, c) (((long long)(x) + 1U) < 0)
#define WRAP(x, c) (((unsigned)(x) + 1U) == 0U)
#define NESTED(x, c) (((c) ? (x) : ((c) ? 1 : 0U)) < 0)
#define WIDER_SIGNED(x, c) (((c) ? (long long)(x) : 0U) < 0)
#define SIGNED(x, c) (((c) ? (x) : 0) < 0)

#define ROW(name, expr, type, value, condition, expected)                     \
    static volatile int name##_folded = expr(value, condition);              \
    static int name(void) {                                                  \
        volatile type x = value;                                             \
        volatile int c = condition;                                          \
        int label = 0;                                                       \
        switch (expected) { case expr(value, condition): label = 1; }        \
        int runtime = expr(x, c);                                            \
        if (name##_folded == expected && label && runtime == expected)       \
            return 0;                                                        \
        printf(#name " folded=%d matched_case=%d runtime=%d expected=%d\n",  \
               name##_folded, label, runtime, expected);                     \
        return 1;                                                            \
    }

ROW(wide, WIDE, unsigned long long, 0x100000000ULL, 1, 1)
ROW(zero, WIDE, unsigned long long, 0ULL, 0, 0)
ROW(mixed, MIXED, int, -1, 1, 0)
ROW(reverse, REVERSE, int, -1, 0, 0)
ROW(narrow, NARROW, unsigned char, 1, 1, 1)
ROW(rank, RANK, int, -2, 1, 1)
ROW(wrap, WRAP, int, -1, 1, 1)
ROW(nested, NESTED, int, -1, 1, 0)
ROW(wider_signed, WIDER_SIGNED, int, -1, 1, 1)
ROW(signed_control, SIGNED, int, -1, 1, 1)

int main(void) {
    volatile int choose = 0;
    int calls = 0;
    unsigned selected = choose ? ++calls : 7U;
    int failures = (selected != 7U || calls != 0);
    static volatile unsigned long long widened = 1 ? -1 : 0U;
    static volatile double converted = 1 ? -1 : 0U;
    static volatile _Bool truth = 1 ? 2 : 0U;
    enum { folded_enum = (1 ? -1 : 0U) < 0 };
    enum { lazy_enum = (1 ? -1 : (1U / 0U)) < 0 };
    failures += folded_enum != 0;
    failures += lazy_enum != 0;
    failures += converted != 4294967295.0;
    failures += !truth;
    failures += widened != 4294967295ULL;
    return failures + wider_signed() + wide() + zero() + mixed() + reverse() + narrow()
           + rank() + wrap() + nested() + signed_control();
}
