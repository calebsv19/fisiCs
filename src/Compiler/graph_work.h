// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "Compiler/semantic_project_manifest.h"
#include <stdio.h>
#include <stdlib.h>

/* Per offline build, shared across joins. Charge before entering a scan. */
#define FISICS_GRAPH_JOIN_BUDGET ((size_t)64 * 1024 * 1024)
static inline bool graph_work_limit(size_t *limit, FisicsSemanticProjectDiagnostic *d) {
    const char *text = getenv("FISICS_GRAPH_JOIN_LIMIT");
    *limit = FISICS_GRAPH_JOIN_BUDGET;
    if (!text) return true;
    size_t value = 0;
    for (const char *p = text; *p; ++p) {
        if (*p < '0' || *p > '9' || value > (FISICS_GRAPH_JOIN_BUDGET - (size_t)(*p-'0')) / 10)
            goto invalid;
        value = value * 10 + (size_t)(*p-'0');
    }
    if (!value) goto invalid;
    *limit = value;
    return true;
invalid:
    if (d) snprintf(d->message, sizeof(d->message), "invalid FISICS_GRAPH_JOIN_LIMIT");
    return false;
}

static inline bool graph_charge_join(size_t *remaining, size_t rows, size_t columns,
                                     FisicsSemanticProjectDiagnostic *d) {
    if (rows && columns > *remaining / rows) {
        if (d) snprintf(d->message, sizeof(d->message), "project graph join work limit exceeded");
        return false;
    }
    *remaining -= rows * columns;
    return true;
}
