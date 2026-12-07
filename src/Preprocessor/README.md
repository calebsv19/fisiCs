# Preprocessor

Macro handling, conditional skipping, and include resolution live here. This is a full C99-style preprocessing stage that transforms the lexer’s raw token buffer before the parser sees it.

## Files

- `macro_table.h/.c`
  - Owning structure for macros. Supports both object-like and function-like entries, tracks definition ranges, clones body tokens, and keeps a stack of active expansions so diagnostics can cite spelling vs expansion sites and guard against recursion.
  - API surface: `macro_table_create/destroy`, `macro_table_define_*`, `macro_table_lookup`, `macro_table_undef`, plus `macro_table_push_expansion` / `macro_table_pop_expansion` helpers.
- `macro_expander.h/.c`
  - Expansion coordinator that walks token streams, performs substitution, stringification (`#`), token pasting (`##`), variadic handling (`__VA_ARGS__`), and builtin macro emission. Each emitted token records both the macro body location and the call site so diagnostics can reference both.
- `macro_expander_support.c` + `macro_expander_internal.h`
  - Private support seam for macro argument parsing/packing, token-buffer ownership helpers, and recursive argument expansion. Keeps the high-risk substitution/orchestration logic in `macro_expander.c` while isolating the lower-coupled storage and argument-prep machinery.
- `preprocessor_external.h/.c`
  - Private helper for hybrid/system-include external preprocessing. Builds the subprocess command, appends include search paths, captures tool output, strips stray directives that should not reach the parser, and hands filtered text back for re-lexing.
- `preprocessor_include_support.h/.c`
  - Private include-handling support seam for literal operand parsing, suspicious include-name filtering, classic guard detection, include-summary action/probe classification, and replay/profiling helpers used by recursive include dispatch. Keeps `preprocessor_directives.c` focused on directive execution while isolating the high-churn include-summary analysis lane.
- `preprocessor_include_profile.c`
  - Private include-summary profiling and replay-toggle helpers used by include dispatch and summary replay selection.
- `preprocessor_include_directive.c`
  - Private include-directive execution seam for `#include` / `#include_next`. Expands include operands, resolves files, updates include graph records, short-circuits pragma-once and guard-protected headers, and dispatches recursive include bodies through the summary replay fast paths or the full token walk.
- `preprocessor_driver_support.c`
  - Private driver-support seam for directive-line cloning, `_Pragma` skipping, chunk flush/expansion diagnostics, token-cost counting, and layout-debug gating shared by the main driver and summary replay lanes.
- `preprocessor_builtins.c`
  - Private builtin/bootstrap seam for predefined macro registration and CLI `-D` normalization/tokenization. Keeps `preprocessor.c` focused on lifecycle setup while isolating the target-profile and command-line macro lane.
- `preprocessor_summary_replay.c`
  - Private replay seam for include-summary router/scaffold/full replay and replay-time conditional orchestration. Keeps the summary fast path out of the main token-scanning host.
- `preprocessor_summary_replay_helpers.c` + `preprocessor_summary_replay_internal.h`
  - Private support seam for include-summary replay helper logic: replay-kind profiling counters, router trace gating, raw-range direct-clone rules, and pragma-once replay marking.
- `include_resolver_internal.h`, `include_resolver_profile.c`, `include_resolver_cache.c`, and `include_resolver_virtual.c`
  - Private resolver support seams for first-include profiling/reporting, include-path hinting and request-cache hashing, and built-in virtual platform header shims. These keep `include_resolver.c` focused on filesystem probing, search-order orchestration, and public resolver cache ownership.
- `pp_expr.h/.c`
  - Tiny expression evaluator for `#if` / `#elif`. Parses the limited preprocessor grammar (unary, multiplicative/additive, shifts, comparisons/equality, bitwise/logical ops, ternary), caps arithmetic to 32-bit results, folds `defined(name)` queries via the shared macro table, and treats all other identifiers as `0`.
- `preprocessor.h/.c`
  - High-level driver host that scans the lexer’s token buffer, routes directives and conditionals, and flushes active chunks through the expander before handing them to the parser. Builtin/bootstrap setup, shared flush helpers, and include-summary replay now live in sibling private seams so the owner file stays on lifecycle and orchestration. A `--preserve-pp` flag or `PRESERVE_PP_NODES=1` keeps lightweight directive AST nodes when tooling needs them; otherwise the parser never sees `#` tokens.
- `preprocessor_directives.c`
  - Directive handlers for `#define`, `#undef`, `#pragma`, and `#line`. Include execution keeps the same `process_include` entrypoint but lives in `preprocessor_include_directive.c` so this file stays focused on non-include directive parsing.
- `include_resolver.h/.c`
  - Resolves quoted vs. system includes using `INCLUDE_PATHS` (make variable, defaults to `include`) plus optional `SYSTEM_INCLUDE_PATHS`, caches file contents + mtimes, tracks `#pragma once` and classic guards, records dependency edges for JSON emission, and understands `#include_next` by skipping the directory that produced the current header. Profiling, request-cache/hint support, and virtual shim handling live in private sibling resolver modules.
  - Write the include graph to JSON via `include_graph_write_json`; surfaced to users with `--emit-deps-json <file>` or `EMIT_DEPS_JSON=path`.

## Usage notes
- Macro parameters may use C keyword spellings (for example `return` in IOKit macros); only their replacement-list references are treated as parameters. Standalone null directives (`#`, including a following comment) are consumed; stray mid-line hashes remain invalid.
- Underscored SDK version pp-numbers such as `10_0` survive macro processing for discarding, stringification or pasting into identifiers; surviving numeric tokens are diagnosed before C parsing. This is bounded support for these spellings, not a complete preprocessing-number grammar implementation.
- GNU trailing named variadic parameters (`name...`) are accepted for system-header compatibility and normalized to the existing variadic expansion path. Substitution, stringification and token pasting follow that path; GNU comma swallowing (` , ##name` or `, ##__VA_ARGS__`) removes the comma for omitted tails, retaining it for explicitly empty or expands-to-empty arguments. Variadic parameters must be last and parameter names must be unique.
- All tokens carry spelling, macro call-site, and macro definition ranges; AST nodes inherit this so diagnostics can cite both sites.
- Unknown identifiers in `#if` expressions evaluate to `0`; `defined(name)` consults the shared macro table.
- The preprocessor owns include caching; the lexer only tokenizes a resolved file once. The include graph is attached to `CompilerContext` for downstream tooling.
- Dependency graph can be dumped to JSON for build tools/IDEs (`--emit-deps-json` or `EMIT_DEPS_JSON`).

## Tests
Run `make preprocessor-tests` to exercise stringify/paste, variadics, nested expansion, conditional skipping, include resolution (quoted vs. system, pragma once), directive preservation, and the `pp_expr` evaluator.

As new behaviours land, extend this README with their responsibilities and external APIs so downstream phases know how to call into the preprocessor layer.

Macro expansion has a cumulative 256 MiB token-copy work budget per translation unit, including intermediate substitutions. Set `FISICS_MACRO_WORK_BYTES` to a smaller positive byte count to exercise a tighter limit.
