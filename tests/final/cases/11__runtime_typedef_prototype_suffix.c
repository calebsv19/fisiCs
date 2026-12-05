typedef unsigned Count;
typedef Count Alias;
int one(Count) __asm("_one");
int two(Count, Alias) __attribute__((unused));
int three(Alias) __asm("_three") __attribute__((unused));
int plain(Count);
int one(Count x) { return x == 7u ? 11 : 1; }
int two(Count x, Alias y) { return (int)(x + y); }
int three(Alias x) { return (int)x + 3; }
int plain(Count x) { return (int)x; }
/* Ordinary identifier-list definitions remain old-style. */
int legacy(x, y) int x; unsigned y; { return x + (int)y; }
int main(void) {
    return one(7u) != 11 || two(2u, 3u) != 5 || three(4u) != 7 ||
           plain(9u) != 9 || legacy(-3, 8u) != 5;
}
