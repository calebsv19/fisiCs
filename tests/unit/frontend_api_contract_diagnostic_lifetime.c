// SPDX-License-Identifier: Apache-2.0

#include "Compiler/compiler_context.h"
#include "Compiler/diagnostics.h"
#include "Syntax/syntax_errors.h"
#include "Preprocessor/macro_table.h"
#include "fisics_frontend.h"
#include <pthread.h>
#include <stdio.h>
#include <string.h>

MacroTable* lifetime_table_clone(const MacroTable* table);
void lifetime_table_destroy(MacroTable* table);
static MacroTable* snapshot;
static unsigned snapshots_created;
static unsigned snapshots_released;

MacroTable* macro_table_clone(const MacroTable* table) {
    snapshot = lifetime_table_clone(table);
    if (snapshot) ++snapshots_created;
    return snapshot;
}

void macro_table_destroy(MacroTable* table) {
    if (table && table == snapshot) {
        snapshot = NULL;
        ++snapshots_released;
    }
    lifetime_table_destroy(table);
}

static void* analyze_on_worker(void* unused) {
    (void)unused;
    const char* valid = "#define VALUE 7\nint sample(void) { return VALUE; }\n";
    const char* diagnostic = "int sample(void) { return missing_symbol; }\n";
    for (int i = 0; i < 32; ++i) {
        bool expect_diagnostic = i % 2 != 0;
        const char* source = expect_diagnostic ? diagnostic : valid;
        FisicsAnalysisResult result = {0};
        bool ok = fisics_analyze_buffer("sample.c", source, strlen(source), NULL, &result);
        bool complete = ok && (result.diag_count > 0) == expect_diagnostic;
        fisics_free_analysis_result(&result);
        if (!complete || snapshot || snapshots_created != (unsigned)i + 1 ||
            snapshots_released != snapshots_created)
            return (void*)"analysis did not release its semantic snapshot";
    }
    return NULL;
}

int main(void) {
    CompilerContext* ctx = cc_create();
    if (!ctx) return 1;
    initErrorList(ctx);
    pthread_t worker;
    void* worker_error = NULL;
    if (pthread_create(&worker, NULL, analyze_on_worker, NULL) != 0 ||
        pthread_join(worker, &worker_error) != 0) return 1;
    addError(1, 1, "main thread diagnostic", NULL);
    freeErrorList();
    addError(1, 2, "unbound diagnostic", NULL);
    bool isolated = compiler_diagnostics_error_count(ctx) == 1;
    cc_destroy(ctx);
    if (worker_error) fprintf(stderr, "%s\n", (const char*)worker_error);
    if (!isolated) fprintf(stderr, "diagnostic binding crossed a thread or survived teardown\n");
    return worker_error || !isolated;
}
