#include <string.h>
#define IOKIT(return) (16 | return)
#define TEXT(return) #return
#define NAMED(if,return...) IOKIT(if) + return
int main(void) {
    return IOKIT(3)!=19 || strcmp(TEXT(hello),"hello") || NAMED(2,3)!=21;
}
