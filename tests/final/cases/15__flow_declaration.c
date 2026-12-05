typedef int Transform(int);
int step(int n) { return n + 5; }
int reverse(int n) { return n - 2; }
static int choose(int n) {
    Transform *fn = reverse;
    {
        typedef int Local(int);
        extern Local step;
#if FORM == 1
        Local *fn = step;
        n = (*fn)(n);
#elif FORM == 2
        Local *table[2] = {reverse, step};
        n = (*table[1])(n);
#elif FORM == 3
        Local *fn = n ? step : reverse;
        n = (fn)(n);
#elif FORM == 4
        { extern Transform step; n = step(n); }
#elif FORM == 5
        Local *selected = &step;
        Local **slot = &selected;
        n = (**slot)(n);
#else
        for (int i = 0; i < 1; ++i) { extern Local step; n = step(n); }
#endif
    }
#if BAD_ARITY
    return (*fn)(n, 1);
#else
    return fn(n);
#endif
}
int main(void) { return choose(8) != 11; }
