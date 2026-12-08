# Frontend API (fisics_frontend)

This API exposes the compiler frontend (lex/parse/sema) as a reusable library for IDEs.

The versioned boundary and compatibility policy are defined in:

- `docs/compiler_ide_data_contract.md`

## Usage

```c
#include "fisics_frontend.h"

const char* src = "int main(){ return missing; }";
FisicsAnalysisResult res = {0};
FisicsFrontendOptions opts = {
    .include_paths = NULL, // or an array of -I paths
    .include_path_count = 0,
    .macro_defines = NULL, // e.g., (const char*[]){"DEBUG=1","PLATFORM_MAC"}
    .macro_define_count = 0,
    .overlay_features = FISICS_OVERLAY_NONE, // or FISICS_OVERLAY_PHYSICS_UNITS
};
if (fisics_analyze_buffer("inline.c", src, strlen(src), &opts, &res)) {
    // inspect res.diagnostics / res.tokens / res.symbols
}
fisics_free_analysis_result(&res);
```

- The call allocates a fresh `CompilerContext`, runs the full frontend on the in-memory buffer, and copies results into the `FisicsAnalysisResult`.
- Call `fisics_free_analysis_result` to free owned arrays/strings.

## Result contents
- `diagnostics`: errors/warnings/notes with file/line/column, length, code, and optional hint. Additive taxonomy fields are also provided in current v1 lanes: `severity_id`, `category_id`, and `code_id`. Code values follow the stable v1 diagnostic code lane in `Compiler/diagnostics.h` and emitted-diagnostics metadata in `Compiler/diagnostic_metadata.h`.
- `tokens`: preprocessed token spans with coarse kinds (identifier, keyword, number, string/char, operator, punct, comment).
- `symbols`: top-level and nested symbol metadata with start/end ranges, ownership, deterministic `stable_id` values, and optional ownership link identity via `parent_stable_id` when available.
- `includes`: include usage edges with resolved/unresolved origin info.
- `contract`: metadata describing contract id/version, producer, mode (`strict`/`lenient`), partial/fatal flags, trust fields, and additive capability flags (`capabilities`) for optional consumer lanes.
- `units_attachments`: optional declaration/symbol units metadata exported only when the producer advertises `FISICS_CONTRACT_CAP_EXTENSION_UNITS_ATTACHMENTS`. In contract `1.7.0+`, this lane may also carry optional concrete unit identity fields (`unit_source_text`, `unit_name`, `unit_symbol`, `unit_family`, `unit_resolved`) when `FISICS_CONTRACT_CAP_EXTENSION_UNITS_CONCRETE` is advertised.

Semantic metadata is exported through the additive `FisicsAnalysisResultEx`
API without resizing `FisicsAnalysisResult`. Initialize `abi_version` to
`FISICS_ANALYSIS_RESULT_EX_ABI_VERSION`, initialize `struct_size` to
`sizeof(FisicsAnalysisResultEx)`, enable
`FISICS_OVERLAY_SEMANTIC_METADATA`, and call `fisics_analyze_buffer_ex`.
Accepted records and relationship edges are independently owned, sorted arrays
and are advertised only through
`FISICS_CONTRACT_CAP_EXTENSION_SEMANTIC_METADATA`. Release the complete result
with `fisics_free_analysis_result_ex`; see
`docs/semantic_metadata_export_contract.md` for exact ABI and ownership rules.

## Overlay Options

- `overlay_features` uses the same feature family as the CLI `--overlay=` flag.
- Current public flags include:
  - `FISICS_OVERLAY_NONE`
  - `FISICS_OVERLAY_IDE_METADATA`
  - `FISICS_OVERLAY_PHYSICS_UNITS`
  - `FISICS_OVERLAY_MEMORY_CHECK`
  - `FISICS_OVERLAY_SEMANTIC_METADATA`
- Overlay behavior is opt-in; callers that leave this field at `FISICS_OVERLAY_NONE` stay on the core-C analysis path.

For the current overlay model and `[[fisics::dim(...)]]` syntax, see:

- `docs/extension_overlays.md`

## Ownership and lifetime
- All pointers inside `FisicsAnalysisResult` are owned by the caller after a successful call; free them via `fisics_free_analysis_result`.
- All pointers added by `FisicsAnalysisResultEx` are likewise caller-owned;
  free them via `fisics_free_analysis_result_ex`. The extended destructor is
  idempotent for an initialized result and preserves `abi_version` and
  `struct_size`.
- Input `source` is not modified or retained.

## Units analysis isolation

Each buffer analysis owns its units expression scope and pointer bindings. A caller can retain its result while another analysis uses the same filename and declarations with different macro definitions. By default each result contains the diagnostics for that call. Setting `FISICS_DIAG_DEDUP_GLOBAL=1` explicitly suppresses previously reported matching diagnostics across calls in the process.

Run `make frontend-units-isolation-test` to compare diagnostics and units attachments against fresh-process results for valid inputs, parser errors, units errors, and overlapping calls. The check also runs under `make test` and `make frontend-contract-test`.

## Linking
- Build provides `libfisics_frontend.a` and `fisics_frontend.h`. Link with `-L<repo> -lfisics_frontend -pthread` and include headers from `src/`.
- IDE integration note:
  - Some consumers (for example `../ide`) link profile-specific archives:
    - `libfisics_frontend_unsanitized.a`
    - `libfisics_frontend_sanitized.a`
  - Run `make frontend-rebuild` in `fisiCs` to refresh both archives and update `libfisics_frontend.a` alias.
