#include "11__aggregate_register_boundary.h"

int bad_args;
#define CHECK_GP() (a == 1 && b == 2 && c == 3 && d == 4 && e == 5 && f == 6 && g == 7)
#define CHECK_FP() (h == 1.5 && i == 2.5 && j == 3.5 && k == 4.5 && l == 5.5 && m == 6.5 && n == 7.5)

Pair pair_base(Pair v, int tag) {
    bad_args |= v.x != -19 || v.y != 41 || tag != 9;
    Pair out = {17, -39};
    return out;
}
Pair pair_edge(GENERAL, Pair v, int tag) {
    bad_args |= !CHECK_GP();
    return pair_base(v, tag);
}

Triple triple_base(Triple v, int tag) {
    bad_args |= v.x != 1.25f || v.y != -3.5f || v.z != 8.0f || tag != 9;
    Triple out = {3.25f, -7.5f, 19.0f};
    return out;
}
Triple triple_edge(FLOATING, Triple v, int tag) {
    bad_args |= !CHECK_FP();
    return triple_base(v, tag);
}

Mixed mixed_base(Mixed v, int tag) {
    bad_args |= v.x != -2.5 || v.y != 47 || tag != 9;
    Mixed out = {5.5, -43};
    return out;
}
Mixed mixed_edge(GENERAL, Mixed v, int tag) {
    bad_args |= !CHECK_GP();
    return mixed_base(v, tag);
}

Large large_base(Large v, int tag) {
    bad_args |= v.x != 31 || v.y != -37 || v.z != 43 || tag != 9;
    Large out = {-53, 59, -61};
    return out;
}
Large large_edge(GENERAL, long last, Large v, int tag) {
    bad_args |= !CHECK_GP() || last != 8;
    return large_base(v, tag);
}
