struct Outer { struct Inner { int next; long u, v; } *items; };
struct Envelope {
    union Choice { long wide; int narrow; } choice;
    struct Middle { struct Leaf { long value; } leaves[2]; } middle;
};
int read_item(struct Outer *w) {
    struct Inner entry = w->items[0];
    return entry.next + (int)entry.u + (int)entry.v;
}
static int local_tags(void) {
    struct LocalOuter { struct LocalInner { long value; } *item; };
    struct LocalInner item = {17};
    struct LocalOuter outer = {&item};
    {
        struct ShadowOuter { struct Inner { long x, y; } value; };
        struct Inner inner = {5, 7};
        if (inner.x + inner.y != 12 || sizeof(inner) != 2 * sizeof(long)) return 1;
    }
    return outer.item->value != 17 || sizeof(struct LocalInner) != sizeof(long) ||
           sizeof(struct Inner) != sizeof(int) + 2 * sizeof(long) +
                                   (_Alignof(long) - sizeof(int));
}
int main(void) {
    struct Inner item = {1, 2, 3}; struct Outer outer = {&item};
    union Choice choice = {19}; struct Leaf leaf = {23};
    struct Middle middle = {{{29}, {31}}};
    return read_item(&outer) != 6 || choice.wide != 19 || leaf.value != 23 ||
           middle.leaves[1].value != 31 || local_tags();
}
