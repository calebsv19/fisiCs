#include <pthread.h>
#include "04__c11_tls.h"
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static int ready;
static int release_workers;
struct Context { int value; int error; const int **slot; };
static int enter(const int *value) {
    _Thread_local extern const int *external_guard;
    if (&external_guard != external_slot()) return 1;
    if (external_guard || *private_slot() || *block_slot()) return 2;
    if (*counter_slot() != 17) return 3;
    external_guard = value;
    *private_slot() = value;
    *block_slot() = value;
    *counter_slot() = *value;
    return 0;
}
static int check(const int *value) {
    return external_guard != value || *external_slot() != value ||
           *private_slot() != value || *block_slot() != value ||
           *counter_slot() != *value;
}
static void *worker(void *opaque) {
    struct Context *ctx = opaque;
    ctx->error = enter(&ctx->value);
    ctx->slot = external_slot();
    pthread_mutex_lock(&lock);
    ++ready;
    pthread_cond_broadcast(&changed);
    while (!release_workers) pthread_cond_wait(&changed, &lock);
    pthread_mutex_unlock(&lock);
    ctx->error |= check(&ctx->value);
    return 0;
}
int main(void) {
    int main_value = 31;
    pthread_t a, b;
    struct Context left = {41,0,0};
    struct Context right = {59,0,0};
    if (enter(&main_value)) return 1;
    if (pthread_create(&a,0,worker,&left)) return 2;
    if (pthread_create(&b,0,worker,&right)) return 3;
    pthread_mutex_lock(&lock);
    while (ready != 2) pthread_cond_wait(&changed,&lock);
    int failed = check(&main_value) || left.slot == right.slot ||
                 left.slot == external_slot() || right.slot == external_slot();
    release_workers = 1;
    pthread_cond_broadcast(&changed);
    pthread_mutex_unlock(&lock);
    if (pthread_join(a,0) || pthread_join(b,0)) return 4;
    return failed || left.error || right.error || check(&main_value);
}
