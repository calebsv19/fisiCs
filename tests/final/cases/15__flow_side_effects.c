static int trace;
static int record(int digit, int value) {
    trace = trace * 10 + digit;
    return value;
}
static int evaluate(int take) {
#if FORM == 1
    return record(1,take) && record(2,1);
#elif FORM == 2
    return record(1,take) || record(2,1);
#elif FORM == 3
    return record(1,take) ? record(2,1) : record(3,0);
#elif FORM == 4
    return (record(1,0), take ? record(2,1) : record(3,0));
#elif FORM == 5
    if (record(1,take)) goto selected;
    return record(3,0);
selected:
    return record(2,1);
#else
    do {
        if (record(1,take)) break;
        return record(3,0);
    } while (record(4,0));
    return record(2,1);
#endif
}
int main(void) {
    for (int take = 0; take <= 1; ++take) {
        trace = 0;
        int result = evaluate(take);
#if FORM == 1
        if (result != take || trace != (take ? 12 : 1)) return 1;
#elif FORM == 2
        if (result != 1 || trace != (take ? 1 : 12)) return 2;
#else
        if (result != take || trace != (take ? 12 : 13)) return 3;
#endif
    }
    return 0;
}
