// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "Compiler/semantic_project_manifest.h"

/* Check the bytes actually parsed against an operator-controlled receipt. */
bool fisics_graph_predecessor(const char *canonical_path, const void *bytes,
                             size_t length, bool *verified,
                             FisicsSemanticProjectDiagnostic *diagnostic);
