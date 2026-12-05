#include <stddef.h>
struct Item { const char *name; int kind; };
extern const struct Item items[];
const struct Item items[] = {{"first", 1}, {"second", 2}};
const size_t count = sizeof(items) / sizeof(items[0]);
extern const struct Item items[];
_Static_assert(sizeof(items) / sizeof(items[0]) == 2, "completed record array");
extern int sparse[];
int sparse[] = {[4] = 19};
const size_t sparse_count = sizeof sparse / sizeof sparse[0];
extern const char text[];
const char text[] = "abc";
const size_t text_count = sizeof text;
static unsigned long row_bytes(int cols, int a[][cols]) { return sizeof a[0]; }
int main(void) {
    int rows[2][3];
    return count != 2 || sparse_count != 5 || sparse[4] != 19 || text_count != 4 ||
           row_bytes(3, rows) != 3 * sizeof(int);
}
