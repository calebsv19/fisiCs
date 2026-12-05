#include <stddef.h>
#include <stdio.h>
struct Inner { double values[2][2]; int end; };
struct Record { char lead; struct Inner inner; double tail; };
static struct Record zero = {.lead=7, .inner={0}, .tail=80};
static struct Record partial = {.lead=8, .inner={3,4}, .tail=81};
static struct Record full = {.lead=9, .inner={1,2,3,4,5}, .tail=82};
static struct Record designated = {.lead=10, .inner={3,.end=6}, .tail=83};
static struct Record braced = {.lead=11, .inner={{{1,2},{3,4}},5}, .tail=84};
struct Text { char text[8]; int tail; };
static struct Text text = {"abc", 19};
static struct Record array[2] = {{.lead=12,.inner={3},.tail=85},{.lead=13,.inner={0},.tail=86}};
int main(void) {
 if(zero.lead!=7 || zero.inner.values[0][0]!=0 || zero.inner.end!=0 || zero.tail!=80) return 1;
 if(partial.lead!=8 || partial.inner.values[0][0]!=3 || partial.inner.values[0][1]!=4 || partial.inner.values[1][0]!=0 || partial.inner.end!=0 || partial.tail!=81) return 2;
 if(full.inner.values[1][1]!=4 || full.inner.end!=5 || full.tail!=82) return 3;
 if(designated.inner.values[0][0]!=3 || designated.inner.values[0][1]!=0 || designated.inner.end!=6 || designated.tail!=83) return 4;
 if(braced.inner.values[1][1]!=4 || braced.inner.end!=5 || braced.tail!=84) return 5;
 if(text.text[0]!='a' || text.text[3]!=0 || text.text[7]!=0 || text.tail!=19) return 6;
 if(array[0].lead!=12 || array[0].inner.values[0][0]!=3 || array[0].tail!=85 || array[1].lead!=13 || array[1].tail!=86) return 7;
 printf("%zu %zu %zu %zu\n",sizeof(struct Record),offsetof(struct Record,inner),offsetof(struct Record,tail),sizeof(array));
 return 0;
}
