#ifndef AGGREGATE_REGISTER_BOUNDARY_H
#define AGGREGATE_REGISTER_BOUNDARY_H

typedef struct { long x, y; } Pair;
typedef struct { float x, y, z; } Triple;
typedef struct { double x; long y; } Mixed;
typedef struct { long x, y, z; } Large;

#define GENERAL long a, long b, long c, long d, long e, long f, long g
#define FLOATING double h, double i, double j, double k, double l, double m, double n
extern int bad_args;

Pair pair_base(Pair v, int tag);
Pair pair_edge(GENERAL, Pair v, int tag);
Triple triple_base(Triple v, int tag);
Triple triple_edge(FLOATING, Triple v, int tag);
Mixed mixed_base(Mixed v, int tag);
Mixed mixed_edge(GENERAL, Mixed v, int tag);
Large large_base(Large v, int tag);
Large large_edge(GENERAL, long last, Large v, int tag);
#endif
