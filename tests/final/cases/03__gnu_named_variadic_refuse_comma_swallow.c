#define BAD(first, tail...) first, ##tail
int x[] = {BAD(1)};
int main(void) { return 0; }
