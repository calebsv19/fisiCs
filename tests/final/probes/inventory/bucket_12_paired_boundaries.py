"""Paired syntax and constraint witnesses. Controls compile and execute with REPAIRED."""
import os
from pathlib import Path

from lib.models import DiagnosticExpectation, DiagnosticJsonProbe, RuntimeProbe

PROBES = Path(__file__).resolve().parents[1]
CASES = PROBES.parent / "cases"
# Each line marks the single changed statement or directive in the invalid source.
FRONTIER_CASES = {
    "do_while": (6, "12__reject_do_while_delimiter", "12__runtime_do_while_delimiter"),
    "trailing_call_comma": (8, "11__reject_trailing_call_comma", "11__runtime_initializer_trailing_comma"),
    "member_selector": (7, "12__reject_numeric_member", "12__runtime_named_member"),
    "subscript": (6, "07__reject_pointer_subscript_double", "07__runtime_pointer_subscript"),
    "pointer_difference": (6, "07__reject_pointer_difference_base", "07__runtime_compatible_pointer_difference"),
    "row_extent": (6, "07__reject_row_extent", "07__runtime_row_extent"),
    "row_parameter": (7, "07__reject_row_parameter", "07__runtime_row_parameter"),
    "negative_extent": (5, "08__reject_constant_negative_bound", "08__runtime_constant_positive_bound"),
    "void_object": (5, "04__reject_void_object", "04__runtime_valid_object"),
    "nested_designator": (7, "08__reject_nested_designator", "08__runtime_nested_designator_checked"),
    "duplicated_member_location": (6, "04__reject_duplicate_member_location", "04__runtime_distinct_member"),
    "invalid_stringize": (4, "03__reject_invalid_stringize", "03__runtime_valid_stringize"),
    "invalid_paste": (4, "03__reject_invalid_paste", "03__runtime_valid_paste"),
    "duplicate_macro_parameter": (4, "03__reject_duplicate_macro_formal", "03__runtime_distinct_macro_formals"),
}

DIAG_JSON_PROBES = [
    DiagnosticJsonProbe(
        probe_id="12__paired_frontier_" + name,
        source=PROBES / "diagnostics" / ("12__paired_frontier_" + name + ".c"),
        note="Strict constraint and location witness with a separately executable repaired neighbor.",
        fisics_args=["-c", "-o", os.devnull],
        expected_diagnostics=[DiagnosticExpectation(line=line, severity="error")],
        allowed_exit_codes=(1,),
        promoted_test_id=owner,
    )
    for name, (line, owner, _) in FRONTIER_CASES.items()
]

RUNTIME_PROBES = [
    RuntimeProbe(
        probe_id="12__paired_frontier_control_" + name,
        source=PROBES / "diagnostics" / ("12__paired_frontier_" + name + ".c"),
        note="Passing threshold for the corresponding strict frontier.",
        fisics_args=["-DREPAIRED"],
        clang_args=["-DREPAIRED"],
        expected_exit_code=0,
        expected_stdout="",
        expected_stderr="",
        promoted_test_id=owner,
    )
    for name, (_, _, owner) in FRONTIER_CASES.items()
]

# These final tests enforce exit status. Their companion records identify the
# first failing construct without making incidental recovery messages contractual.
PRIMARY_RECORDS = [
    ("12__paired_callback_declarator_initializer_separator", "12__paired_callback_declarator", 1, 15, 1000),
    ("12__paired_callback_declarator_argument_delimiter", "12__paired_callback_declarator", 4, 24, 1000),
    ("12__paired_typedef_initializers_designator_delimiter", "12__paired_typedef_initializers", 2, 11, 1000),
    ("12__paired_typedef_initializers_sizeof_bitfield", "12__paired_typedef_initializers", 4, 18, 2000),
    ("12__paired_typedef_initializers_address_bitfield", "12__paired_typedef_initializers", 5, 20, 2000),
    ("12__paired_typedef_initializers_assign_array", "12__paired_typedef_initializers", 6, 22, 2000),
    ("12__paired_control_grammar_duplicate_case", "12__paired_control_grammar", 2, 16, 2000),
    ("12__paired_control_grammar_case_delimiter", "12__paired_control_grammar", 3, 18, 1000),
    ("15__paired_units_callback_comparison", "15__paired_units_callback", 5, 26, 4104),
]
DIAG_JSON_PROBES += [
    DiagnosticJsonProbe(
        probe_id=owner + "_primary_record",
        source=CASES / (fixture + ".c"),
        note="Required atomic diagnostic for the paired stable rejection.",
        fisics_args=[*(["--overlay=physics-units"] if owner.startswith("15__") else []),
                     f"-DFAULT={fault}", "-c", "-o", os.devnull],
        expected_diagnostics=[DiagnosticExpectation(code=code, line=line, severity="error")],
        allowed_exit_codes=(1,),
        promoted_test_id=owner,
    )
    for owner, fixture, fault, line, code in PRIMARY_RECORDS
]

# These branches have healthy counterparts in the registered paired manifest.
DIAG_JSON_PROBES += [
    DiagnosticJsonProbe(
        probe_id="12__paired_frontier_" + name,
        source=CASES / (fixture + ".c"),
        note="Invalid branch adjacent to a stable executable control.",
        fisics_args=[f"-DFAULT={fault}", "-c", "-o", os.devnull],
        expected_diagnostics=[DiagnosticExpectation(line=line, severity="error")],
        allowed_exit_codes=(1,),
        promoted_test_id=owner,
    )
    for name, fixture, fault, line, owner in [
        ("callback_subscript", "12__paired_callback_declarator", 3, 22, "11__reject_callback_subscript"),
        ("callback_row_decay", "12__paired_callback_declarator", 5, 26, "11__reject_callback_row_decay"),
        ("nested_array_bound", "12__paired_typedef_initializers", 1, 9, "08__reject_nested_designator_index_bound"),
    ]
]

# Paired runtime forms discriminate array operand order, implicit promotions,
# and file-scope address constant initialization.
for fixture, suffix, flags, note, owner in [
    ("bool_index", "direct", [], "A _Bool index selects offset zero or one.", "07__runtime_bool_index_direct"),
    ("bool_index", "promoted", ["-DEXPLICIT_PROMOTION"], "Explicit integer promotion of the same index.", "07__runtime_bool_index_promoted"),
    ("reversed_subscript", "reversed", [], "An integer can be the first operand of subscripting.", "07__runtime_reversed_row"),
    ("reversed_subscript", "conventional", ["-DCONVENTIONAL_ORDER"], "The same row in conventional operand order.", "07__runtime_conventional_row"),
    ("static_address_offset", "offset", [], "An address constant may include an integer offset.", "08__runtime_static_address_offset"),
    ("static_address_offset", "element", ["-DELEMENT_ADDRESS"], "Take the address of the first array element.", "08__runtime_static_address_element"),
    ("static_address_offset", "base", ["-DDIRECT_ADDRESS"], "Initialize the same pointer with its array base.", "08__runtime_static_address_base"),
]:
    RUNTIME_PROBES.append(
        RuntimeProbe(
            probe_id=f"12__paired_{fixture}_{suffix}",
            source=PROBES / "runtime" / f"12__paired_{fixture}.c",
            note=note,
            fisics_args=flags,
            clang_args=flags,
            expected_exit_code=0,
            expected_stdout="",
            expected_stderr="",
            promoted_test_id=owner,
        )
    )
