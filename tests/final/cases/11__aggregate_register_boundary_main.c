#include <stdio.h>
#include "11__aggregate_register_boundary.h"

#define GP 1, 2, 3, 4, 5, 6, 7
#define FP 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5

/* A volatile function pointer preserves the indirect call under optimization.
   The callee checks incoming fields and the caller checks independent returns. */
#define CHECK(type, name, signature, args, fields)                            \
    do {                                                                     \
        type (*volatile fn) signature = name;                                \
        for (int indirect = 0; indirect <= 1; ++indirect) {                   \
            bad_args = 0;                                                    \
            type out;                                                        \
            if (indirect) out = fn args; else out = name args;               \
            if (bad_args || !(fields)) {                                     \
                printf(#name " indirect=%d args_ok=%d result_ok=%d\n",        \
                       indirect, !bad_args, !!(fields));                     \
                ++failures;                                                  \
            }                                                                \
        }                                                                    \
    } while (0)

int main(void) {
    int failures = 0;
    Pair p = {-19, 41};
    Triple t = {1.25f, -3.5f, 8.0f};
    Mixed m = {-2.5, 47};
    Large l = {31, -37, 43};
    CHECK(Pair, pair_base, (Pair, int), (p, 9), out.x == 17 && out.y == -39);
    CHECK(Pair, pair_edge, (GENERAL, Pair, int), (GP, p, 9), out.x == 17 && out.y == -39);
    CHECK(Triple, triple_base, (Triple, int), (t, 9), out.x == 3.25f && out.y == -7.5f && out.z == 19.0f);
    CHECK(Triple, triple_edge, (FLOATING, Triple, int), (FP, t, 9), out.x == 3.25f && out.y == -7.5f && out.z == 19.0f);
    CHECK(Mixed, mixed_base, (Mixed, int), (m, 9), out.x == 5.5 && out.y == -43);
    CHECK(Mixed, mixed_edge, (GENERAL, Mixed, int), (GP, m, 9), out.x == 5.5 && out.y == -43);
    CHECK(Large, large_base, (Large, int), (l, 9), out.x == -53 && out.y == 59 && out.z == -61);
    CHECK(Large, large_edge, (GENERAL, long, Large, int), (GP, 8, l, 9), out.x == -53 && out.y == 59 && out.z == -61);
    return failures;
}
