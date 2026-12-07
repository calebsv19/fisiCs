// SPDX-License-Identifier: Apache-2.0
#include "AST/ast_storage.h"
#include <stdlib.h>

typedef struct AstAllocationPage {
    struct AstAllocationPage* previous;
    size_t count;
    void* allocations[128];
} AstAllocationPage;

static _Thread_local AstStorage* active;

AstStorage* astStorageBind(AstStorage* storage) {
    AstStorage* previous = active;
    active = storage;
    return previous;
}

bool astStorageIsBound(void) { return active != NULL; }

bool astStorageOwn(void* allocation) {
    if (!active || !allocation) return true;
    return astStorageOwnGroup(&allocation, 1);
}

/* Adopt the entire group or leave every allocation with the caller. */
bool astStorageOwnGroup(void* const* allocations, size_t count) {
    if (!active || !count) return true;
    AstAllocationPage* page = active->pages;
    size_t capacity = sizeof(page->allocations) / sizeof(page->allocations[0]);
    if (count > capacity) return false;
    if (!page || capacity - page->count < count) {
        page = malloc(sizeof(*page));
        if (!page) return false;
        page->previous = active->pages;
        page->count = 0;
        active->pages = page;
    }
    for (size_t i = 0; i < count; ++i) page->allocations[page->count++] = allocations[i];
    return true;
}

void* astStorageAlloc(size_t bytes) {
    void* data = malloc(bytes);
    if (!astStorageOwn(data)) {
        free(data);
        return NULL;
    }
    return data;
}

void astStorageDestroy(AstStorage* storage) {
    while (storage->pages) {
        AstAllocationPage* page = storage->pages;
        storage->pages = page->previous;
        for (size_t i = 0; i < page->count; ++i) free(page->allocations[i]);
        free(page);
    }
}
