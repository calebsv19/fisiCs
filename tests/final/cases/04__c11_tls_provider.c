#include "04__c11_tls.h"
_Thread_local const int *external_guard;
_Thread_local static const int *private_guard;
static int _Thread_local counter = 17;
const int **external_slot(void) { return &external_guard; }
const int **private_slot(void) { return &private_guard; }
const int **block_slot(void) {
    const static _Thread_local int *guard;
    return &guard;
}
int *counter_slot(void) { return &counter; }
