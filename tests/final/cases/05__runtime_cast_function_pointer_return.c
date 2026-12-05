/* Match the called function's actual type; cast via another function pointer. */
typedef void *id;
typedef void *SEL;
static const char *answer(id object, SEL selector) {
    return object == selector ? "same" : "different";
}
int main(void) {
    int object;
    void (*dispatch)(void) = (void (*)(void))answer;
    const char *path = ((const char *(*)(id, SEL))dispatch)(&object, &object);
    const char *other = ((const char *(*)(id, SEL))dispatch)(&object, (void *)0);
    return path[0] != 's' || other[0] != 'd';
}
