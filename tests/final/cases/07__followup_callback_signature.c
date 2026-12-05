typedef int (*Callback)(int);
#if FORM == 1
typedef double (*Other)(int);
#elif FORM == 2
typedef int (*Other)(double);
#else
typedef int (*Other)(int);
#endif
int main(void) {
    Callback a = 0;
    Other b = 0;
    Callback *p = &a;
    return p == &b;
}
