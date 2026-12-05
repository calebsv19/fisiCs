/* Array decay must preserve pointer-field values for indexing and calls. */
#include <stdlib.h>
#include <string.h>
typedef struct { void *(*allocate)(size_t); void (*deallocate)(void*); void *(*reallocate)(void*, size_t); } Hooks;
typedef struct { unsigned char *buffer; size_t length; size_t offset; size_t depth; int noalloc; int format; Hooks hooks; } Buffer;
static void *print(const Hooks *hooks) {
 Buffer buffer[1]; memset(buffer, 0, sizeof(buffer));
 buffer->buffer = hooks->allocate(256); buffer->length=256; buffer->hooks=*hooks;
 buffer->buffer[0]='x'; buffer->offset=1;
 return hooks->reallocate(buffer->buffer, buffer->offset+1);
}
int main(void) { Hooks hooks={malloc,free,realloc}; char *p=print(&hooks); if(!p) return 1; int bad=p[0]!='x'; free(p); return bad; }
