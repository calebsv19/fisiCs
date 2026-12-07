// SPDX-License-Identifier: Apache-2.0
#include "Compiler/compiler_context.h"
#include "Compiler/diagnostics.h"
#include "Syntax/syntax_errors.h"
#include "fisics_frontend.h"

#include <pthread.h>
#include <string.h>

static void* analyze_on_worker(void* input) {
    const char* source = input;
    for (int i = 0; i < 32; ++i) {
        FisicsAnalysisResult result = {0};
        bool ok = fisics_analyze_buffer("sample.c", source, strlen(source), NULL, &result);
        bool complete = ok && result.diag_count == 0 && result.symbol_count > 0;
        fisics_free_analysis_result(&result);
        if (!complete) return (void*)"incomplete analysis";
    }
    return NULL;
}

int main(int argc, char** argv) {
    const char* source = "#define VALUE 7\nint sample(void) { return VALUE; }\n";
    if (argc == 2 && strcmp(argv[1], "pointer") == 0)
        source = "#define PICK(x) (x)\nint sample(const int *p) { int x = *p; return PICK(x); }\n";
    else if (argc != 1) return 2;
    CompilerContext* ctx = cc_create();
    if (!ctx) return 1;
    initErrorList(ctx);
    pthread_t worker;
    void* error = NULL;
    if (pthread_create(&worker, NULL, analyze_on_worker, (void*)source) ||
        pthread_join(worker, &error)) return 1;
    addError(1, 1, "main thread diagnostic", NULL);
    freeErrorList();
    addError(1, 2, "unbound diagnostic", NULL);
    bool isolated = compiler_diagnostics_error_count(ctx) == 1;
    cc_destroy(ctx);
    return error || !isolated;
}
