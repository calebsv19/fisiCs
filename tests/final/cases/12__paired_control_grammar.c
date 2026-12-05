enum Choice { LEFT = 3, RIGHT = 7 };

int main(void) {
    int count = 0;
    for (int i = 0; i < 2; ++i) {
#if FAULT == 1
        count += i ? RIGHT, LEFT;
#else
        count += i ? RIGHT : LEFT;
#endif
    }
    switch (count) {
    case LEFT:
        return 1;
#if FAULT == 2
    case 1 + 2:
#elif FAULT == 3
    case RIGHT + LEFT;
#elif FAULT == 4
    case count:
#else
    case RIGHT + LEFT:
#endif
        return 0;
    default:
        return 2;
    }
}
