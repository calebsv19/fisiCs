typedef int (*Callback)(int);
static int add(int x) { return x + 4; }
int main(void) {
    Callback local = add;
    Callback other = add;
    void *raw = &local;
    Callback *slot = raw;
#if BAD
    int unrelated = 3;
    return slot == &unrelated;
#else
    if (slot != &local || &other == slot) return 1;
    return (*slot)(3) != 7;
#endif
}
