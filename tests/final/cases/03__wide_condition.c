#define WIDE (1ULL << 32)

int main(void) {
#if 0x100000000ULL
#else
    return 11;
#endif
#if 0
    return 12;
#elif WIDE
#else
    return 13;
#endif
#if !(WIDE - 1) || !(WIDE + 1)
    return 14;
#endif
#if WIDE - WIDE
    return 15;
#endif
#if -4294967296LL
#else
    return 16;
#endif
    return 0;
}
