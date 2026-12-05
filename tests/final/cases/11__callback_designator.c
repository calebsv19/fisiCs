static int identity(int n) { return n; }
int main(void) {
    int (*fp)(int) = identity;
#ifdef WRONG_ARITY
    return (*fp)(7, 3);
#elif defined(FUNCTION_INDEX)
    return fp[0](7);
#else
    return fp(3) != 3 || (*fp)(7) != 7;
#endif
}
