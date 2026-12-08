#define PICK(c, a, b) ((c) ? (a) : (b))

int main(void) {
#if (1 ? -1 : 0U) < 0
    return 21;
#endif
#if 0
    return 22;
#elif PICK(0, 0U, -1) < 0
    return 23;
#endif
#if (1 ? -1 : (1 + 0U / 0)) < 0
    return 24;
#endif
#if (0 ? (0 ? 1 : ~0U) : -1) < 0
    return 25;
#endif
#if (1 ? -1 : (1 << 0U)) >= 0
    return 26;
#endif
#if (1 ? -1 : !(0U / 0)) >= 0
    return 27;
#endif
#if (1 ? -1 : (0U != 0)) >= 0
    return 28;
#endif
#if (0U ? 1 : -1) >= 0
    return 29;
#endif
    return 0;
}
