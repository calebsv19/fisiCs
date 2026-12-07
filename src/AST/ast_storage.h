// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef struct AstStorage {
    struct AstAllocationPage* pages;
} AstStorage;

/* Constructors can be called without a parser. A bound compiler context owns
 * allocations through semantic analysis and code generation, including nodes
 * abandoned by speculative parses. Bindings nest independently per thread. */
AstStorage* astStorageBind(AstStorage* storage);
bool astStorageIsBound(void);
void* astStorageAlloc(size_t bytes);
bool astStorageOwn(void* allocation);
bool astStorageOwnGroup(void* const* allocations, size_t count);
void astStorageDestroy(AstStorage* storage);
