#include <stddef.h>
#include <string.h>
typedef struct { char label[352]; size_t count; char properties[1536]; } Info;
typedef struct { char id[72]; Info draft,observed; } State;
static State state; static Info info;
int main(void) { memset(&info,0,sizeof(info));strcpy(info.label,"hello");info.count=3;state.draft=state.observed=info;
 if(state.draft.count!=3 || state.observed.count!=3) return 1;
 if(strcmp(state.draft.label,"hello") || strcmp(state.observed.label,"hello")) return 2;
 return 0;}
