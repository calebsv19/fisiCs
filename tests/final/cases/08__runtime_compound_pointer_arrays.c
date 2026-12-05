/* Consumer regression: type-name pointers must bind after array suffixes. */
static const char *label(unsigned index) {
    return (const char *[]){"All", "Design", "Reference"}[index];
}
static int plus(int n) { return n + 3; }
int main(void) {
    int a = 4, b = 9;
    int *p = &a;
    if (label(0)[0] != 'A' || label(1)[0] != 'D' || label(2)[0] != 'R') return 1;
    if (*((int *[2]){&a, &b})[1] != 9) return 2;
    if (*((int *const []){&a, &b})[0] != 4) return 3;
    if (**((int **[]){&p})[0] != 4) return 4;
    if (*(int *){&a} != 4) return 5;
    if (((int (*[])(int)){plus})[0](6) != 9) return 6;
    if (((const char *[2][2]){{"A", "B"}, {"C", "D"}})[1][0][0] != 'C') return 7;
    return 0;
}
