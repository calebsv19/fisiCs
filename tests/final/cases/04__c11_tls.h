#ifndef C11_TLS_TEST_H
#define C11_TLS_TEST_H
extern _Thread_local const int *external_guard;
const int **external_slot(void);
const int **private_slot(void);
const int **block_slot(void);
int *counter_slot(void);
#endif
