// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Extensions/extension_hooks.h"

/* A common scalar storage annotation at a statement reached through C control flow. */
const FisicsUnitsAnnotation* fisics_units_store_flow(struct CompilerContext* ctx, struct Scope* scope,
                                                     struct ASTNode* body, const struct ASTNode* store,
                                                     const struct ASTNode* pointer);
