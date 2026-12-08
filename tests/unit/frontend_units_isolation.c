// SPDX-License-Identifier: Apache-2.0
#include "fisics_frontend.h"
#include "Utils/profiler.h"
#include "Extensions/Units/units_access_semantics.h"

#include <inttypes.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char source[] =
    "#ifdef CLOCK\n"
    "#define ATTR [[fisics::dim(time)]] [[fisics::unit(second)]]\n"
    "#else\n"
    "#define ATTR [[fisics::dim(length)]] [[fisics::unit(meter)]]\n"
    "#endif\n"
    "double sample ATTR;\n"
    "void check(void) {\n"
    "  double *p = &sample;\n"
    "#ifdef MISMATCH\n"
    "  double readback [[fisics::dim(mass)]] = *p;\n"
    "#else\n"
    "  double readback ATTR = *p;\n"
    "#endif\n"
    "}\n"
    "#ifdef BROKEN\nint incomplete = ;\n#endif\n";

typedef struct {
    char variant;
    FisicsAnalysisResult result;
} Analysis;

static void *analyze(void *arg) {
    Analysis *call = arg;
    const char *defines[2];
    FisicsFrontendOptions opts = {.overlay_features = FISICS_OVERLAY_PHYSICS_UNITS,
                                  .macro_defines = defines};
    if (call->variant != 'A') defines[opts.macro_define_count++] = "CLOCK";
    if (call->variant == 'M') defines[opts.macro_define_count++] = "MISMATCH";
    if (call->variant == 'S') defines[opts.macro_define_count++] = "BROKEN";
    if (!fisics_analyze_buffer("same.c", source, strlen(source), &opts, &call->result)) {
        fprintf(stderr, "analysis %c returned no result\n", call->variant);
        exit(1);
    }
    return NULL;
}

// Only the test copy of the expression walker calls this wrapper. Run B to
// completion while A has a live pointer binding, then resume the real lookup.
static Analysis *pending;
void isolation_record_access_result(CompilerContext *ctx, struct ASTNode *node) {
    if (pending) {
        pthread_t worker;
        Analysis *call = pending;
        pending = NULL;
        if (pthread_create(&worker, NULL, analyze, call) || pthread_join(worker, NULL)) exit(1);
    }
    fisics_units_record_access_result(ctx, node);
}

static void field(const char *text) {
    if (text) printf(" %zu:%s", strlen(text), text);
    else printf(" null");
}

static void snapshot(const Analysis *call) {
    const FisicsAnalysisResult *r = &call->result;
    puts("BEGIN SNAPSHOT");
    printf("%c %d %d %" PRIu64 " %zu %zu\n", call->variant, r->contract.partial,
           r->contract.fatal, r->contract.capabilities, r->diag_count, r->units_attachment_count);
    for (size_t i = 0; i < r->diag_count; ++i) {
        const FisicsDiagnostic *d = &r->diagnostics[i];
        printf("diag %d %d %d %d %d %d %d %d", d->code_id, d->severity_id, d->category_id,
               d->kind, d->code, d->line, d->column, d->length);
        field(d->file_path); field(d->message); field(d->hint); putchar('\n');
    }
    for (size_t i = 0; i < r->units_attachment_count; ++i) {
        const FisicsUnitsAttachment *a = &r->units_attachments[i];
        printf("unit %d %" PRIu64 " %d %d %d %d %d %d", a->has_symbol_stable_id,
               a->symbol_stable_id, a->start_line, a->start_col, a->end_line, a->end_col,
               a->resolved, a->unit_resolved);
        for (size_t j = 0; j < FISICS_UNITS_DIM_SLOTS; ++j) printf(" %d", a->dim[j]);
        field(a->symbol_name); field(a->source_file_path); field(a->dim_text);
        field(a->unit_source_text); field(a->unit_name); field(a->unit_symbol); field(a->unit_family);
        putchar('\n');
    }
    puts("END SNAPSHOT");
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    if (!strcmp(argv[1], "parallel") || !strcmp(argv[1], "dedup")) {
        Analysis first = {.variant = !strcmp(argv[1], "dedup") ? 'M' : 'A'};
        Analysis second = {.variant = 'M'};
        pthread_t worker;
        if (pthread_create(&worker, NULL, analyze, &second)) return 1;
        analyze(&first);
        if (pthread_join(worker, NULL)) return 1;
        profiler_shutdown();
        snapshot(&first);
        snapshot(&second);
        fisics_free_analysis_result(&first.result);
        fisics_free_analysis_result(&second.result);
        return 0;
    }
    if (strcmp(argv[1], "overlap") == 0) {
        Analysis outer = {.variant = 'M'}, inner = {.variant = 'A'};
        pending = &inner;
        analyze(&outer);
        if (pending) return 2;
        snapshot(&inner);
        fisics_free_analysis_result(&inner.result);
        snapshot(&outer);
        fisics_free_analysis_result(&outer.result);
        return 0;
    }
    if (!*argv[1] || strspn(argv[1], "ABMS") != strlen(argv[1])) return 2;
    Analysis held = {0};
    for (const char *c = argv[1]; *c; ++c) {
        Analysis current = {.variant = *c};
        analyze(&current);
        snapshot(&current);
        if (c == argv[1]) held = current;
        else fisics_free_analysis_result(&current.result);
    }
    if (argv[1][1]) snapshot(&held);
    fisics_free_analysis_result(&held.result);
    return 0;
}
