"""Site and execution oracles for the five mutable storage witnesses."""

import json


def source_site(source, fragment):
    """Find the first character of one uniquely spelled source fragment."""
    text = source.read_text()
    assert text.count(fragment) == 1, (source, fragment)
    offset = text.index(fragment)
    return {
        "file": str(source),
        "line": text.count("\n", 0, offset) + 1,
        "column": offset - text.rfind("\n", 0, offset),
    }


def obligation(report, site, operation):
    matches = [
        row for row in report["obligations"]
        if row["site"] == site and row["operation"] == operation
    ]
    assert len(matches) == 1, (site, operation, matches)
    row = matches[0]
    assert row["strict_required"], (site, row)
    return row


def check_slot_result(source, report):
    row = obligation(report, source_site(source, "s[0];}"), "return")
    assert row["checked"] and row["state"] == "checked", row
    assert row["fact"]["kind"] == "quantity.energy" and row["trust_mask"] == 0, row


def check_contradiction(source, report, diagnostics, fragment, operation):
    site = source_site(source, fragment)
    row = obligation(report, site, operation)
    assert row["state"] == "contradictory" and not row["checked"], row
    assert row["fact"]["kind"] == "quantity.torque", row
    # Both are physical boundary errors, at different operations in these sources.
    errors = [
        (d["code_id"], d["line"], d["column"])
        for d in diagnostics["diagnostics"] if d["severity_name"] == "error"
    ]
    assert errors == [(4316, site["line"], site["column"])], (source, operation, errors)


def check_escaped_root(source, report):
    # x is initialized from the array before its address escapes later in the function.
    row = obligation(report, source_site(source, "x E=s[0]"), "initializer")
    assert not row["checked"] and row["state"] == "unknown", row
    assert row["trust_mask"] == 0 and row["reason"] == "missing physical kind", row
    assert row["loss"] == source_site(source, "s[2];"), row


def run_unescaped_control(run, args, source, out):
    control = out / "late-address-without-escape.c"
    destination = control.with_suffix(".json")
    text = source.read_text()
    assert text.count("double *p=s;") == 1
    control.write_text(text.replace("double *p=s;", ""))
    run(control.stem, [*args, "--emit-physical-semantics-json", destination, control], 0)
    report = json.loads(destination.read_text())
    row = obligation(report, source_site(control, "x E=s[0]"), "initializer")
    assert report["selection"]["accepted"] and row["checked"] and row["state"] == "checked", row
    assert row["fact"]["kind"] == "quantity.energy" and row["trust_mask"] == 0 and row["loss"] is None, row


def check_producer(source, report, *, declared, literal):
    selection = report["selection"]
    assert selection["allow_declared_boundaries"] == declared, selection
    assert selection["allow_literal_assumptions"] == literal, selection
    assert selection["accepted"] == declared, selection
    # The call, its store and the read at return retain the declared-boundary dependency.
    call = source_site(source, "external();")
    for site, operation in [
        (call, "call_result"),
        (source_site(source, "s[0]=external()"), "="),
        (source_site(source, "s[0];}"), "return"),
    ]:
        row = obligation(report, site, operation)
        assert not row["checked"] and row["state"] == "trusted_boundary", row
        assert row["trust_mask"] == 2 and row["loss"] == call, row
    checked = obligation(report, source_site(source, "s[1]=a"), "=")
    assert checked["checked"] and checked["state"] == "checked" and checked["trust_mask"] == 0, checked
    counts = (selection["checked"], selection["permitted_trust"], selection["blocked"])
    assert counts == ((1, 3, 0) if declared else (1, 0, 3)), counts


def run_slot_witnesses(run, compiler, include, fixture, out):
    caller = out / "slot-caller.c"
    caller.write_text(
        "double check(double energy, double torque);\n"
        "int main(void) {\n"
        "    double first = check(3.0, 11.0), second = check(-5.0, 7.0);\n"
        "    if (first == 3.0 && second == -5.0) return 0;\n"
        "    if (first == 11.0 && second == 7.0) return 1;\n"
        "    return 2;\n"
        "}\n"
    )
    for profile, tool, flags in [
        ("off", compiler, []),
        ("units", compiler, ["--overlay=physics-units"]),
        ("physical", compiler, ["--overlay=physics-semantics", "--physical-semantics-policy", fixture / "policy.json"]),
        ("clang", "clang", ["-std=c99", "-Wall", "-Wextra", "-Werror", "-pedantic"]),
    ]:
        for case, expected_exit in [("write-read", 0), ("wrong-read", 1)]:
            # Physical checking rejects the wrong slot before this program can run.
            if case == "wrong-read" and profile == "physical":
                continue
            name = f"{case}-{profile}"
            source = fixture / (case + ".c")
            if profile in ("off", "units"):
                # fisiCs requires the physical overlay for native quantity-kind
                # attributes. Project the same fixture into the selected profile.
                source = out / (name + ".c")
                prefix = "#include <fisics/extensions.h>\n#undef FISICS_QUANTITY_KIND\n#define FISICS_QUANTITY_KIND(x)\n"
                if profile == "off":
                    prefix += "#undef FISICS_DIM\n#define FISICS_DIM(x)\n"
                source.write_text(prefix + f'#include "{case}.c"\n')
            obj = out / f"{name}.o"
            exe = out / name
            run(name + "-compile", [tool, *flags, "-I" + str(include), "-I" + str(fixture), "-c", source, "-o", obj], 0)
            run(name + "-link", [tool, caller, obj, "-o", exe], 0)
            run(name + "-execute", [exe], expected_exit)
