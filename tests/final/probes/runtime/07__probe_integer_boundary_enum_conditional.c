enum { negative = -2 };
enum {
    literal = (1 ? -2 : 0U) == (unsigned)-2,
    named = (1 ? negative : 0U) == (unsigned)-2
};

int main(void) {
    if (!literal) return 1;
    return named ? 0 : 2;
}
