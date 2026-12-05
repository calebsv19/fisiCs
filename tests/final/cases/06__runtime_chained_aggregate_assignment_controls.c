#include <string.h>
struct Record { long tag; char text[80]; int grid[2][3]; };
static struct Record records[3]; static int targets[3], sources;
static struct Record *target(int i) { ++targets[i]; return &records[i]; }
static struct Record source(void) { struct Record r={0}; ++sources; r.tag=71; strcpy(r.text,"copied");r.grid[1][2]=93;return r; }
union Payload { struct Record record; unsigned char raw[sizeof(struct Record)]; };
int main(void) {
 *target(0)=*target(1)=*target(2)=source();
 for(int i=0;i<3;++i) if(targets[i]!=1 || records[i].tag!=71 || strcmp(records[i].text,"copied") || records[i].grid[1][2]!=93) return 1;
 if(sources!=1) return 2;
 union Payload a={0},b={0},c={0};c.record=records[0];a=b=c;
 if(memcmp(&a,&c,sizeof(a)) || memcmp(&b,&c,sizeof(b))) return 3;
 records[0]=records[0]=records[1];
 if(records[0].tag!=71 || records[0].grid[1][2]!=93) return 4;
 return 0;
}
