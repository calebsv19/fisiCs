# Bounded SDK compatibility

Use `-std=gnu11` or append `--compat=gnu` after an explicit `-std=c11` when compiling headers that require the existing GNU compatibility profile. Option order matters: a later strict `-std` selection resets compatibility. These options do not imply complete platform SDK support.

Uninitialized `extern` declarations of incomplete structs and unions are legal at file and block scope. Incomplete object definitions, initializers, arrays with incomplete element types, and `sizeof` of an incomplete object remain errors.

On targets with 32-bit int and 64-bit long, GNU enum compatibility selects a signed or unsigned 32/64-bit carrier from the complete value range. Constants fitting int retain type int; wider constants use the compatible enum carrier. Constant values, signedness, layout, casts, fields, parameters and returns use that representation. Ranges combining negative values with values above the signed 64-bit maximum, literals beyond the integer evaluator's supported range, and implicit successor overflow are rejected. Strict modes retain their int-range requirement. This is not fixed-underlying-type enum syntax support.

The supported inline assembly subset is an empty template with no operands, optionally carrying exactly the `memory` clobber: `__asm__ __volatile__("" ::: "memory")`. It lowers to LLVM side-effecting inline assembly with a memory clobber, preserving a compiler barrier. It is not a CPU hardware fence. Other assembly text, operands and clobbers are explicitly rejected rather than silently dropped.

Stable regressions live in the declarations and statements-controlflow final buckets. The declaration controls include calls and struct returns in both Clang/fisiCs directions. SDK compilation and application/native qualification remain separate gates.

Verify the compiler barrier through LLVM optimization with:

```sh
python3 tests/integration/run_sdk_barrier_ir.py --compiler /path/to/fisics --opt /path/to/llvm/bin/opt --output-dir /fresh/task-owned/barrier-proof
```

The output directory must be new. The check retains the optimized IR and verifies both memory loads remain on opposite sides of the memory-clobber call.

Pointers to function-pointer objects can convert to and from `void *`, as object pointers do. Direct function pointers remain incompatible with `void *`; qualifier loss and incompatible stored function signatures are still rejected. This compatibility does not add fortified runtime bounds checking.

Array operands of `->` use their element type when resolving member expressions. Pointer fields retain their pointer value when indexed or passed to a function, including an indirect allocator call. The lvalues-rvalues bucket includes a reduced allocation/reallocation regression; the types-conversions bucket covers callback-storage conversions.

Explicit integer-to-pointer casts widen narrow signed operands with sign extension and unsigned operands with zero extension to the target pointer width. This preserves negative platform handle constants such as Darwin `RTLD_NEXT`; it does not make fabricated pointers dereferenceable or claim portable integer-to-pointer mappings across platforms.

Chained aggregate assignments preserve the copied record value, including address-backed intermediate results. Pointer arithmetic preserves array decay and the array element stride across further offsets, including unsigned offsets. The pointer operand of `__builtin_object_size` is not evaluated; the existing conservative unknown-size behavior is unchanged, and this is not a new bounds-inference implementation.

On AArch64, homogeneous floating aggregates use a homogeneous LLVM array representation at function boundaries. This preserves whole-group placement when floating argument registers are exhausted and agrees with Clang for the qualified float/double, nested, return and callback cases. Non-homogeneous aggregates retain their existing coercion. Mixed compiler regressions belong to the functions-calls bucket.

ABI coercion is confined to function boundaries: local parameter expressions retain their unpacked C value type, including complex values with real and imaginary components. The mixed-compiler HFA controls also exercise complex arithmetic and callback returns.

Narrow character-array and static string-pointer initializers decode C escapes before emitting constant bytes. Decoded lengths preserve embedded NUL bytes, concatenated literals and declared zero padding. The initializer regression covers file/static/automatic storage and a record field; it does not expand initializer shape admission.

A named static-storage array can decay to an address constant in a file-scope record initializer, including a constant element offset. This admission does not turn an automatic array address or a pointer-variable read into a static initializer constant.

Numeric conversions preserve the signedness of integer types through nested and block-scoped typedef aliases. This includes unsigned byte color channels converted to wider integers or floating-point renderer inputs. Stable expression regressions cover nested unsigned aliases, signed controls, local shadowing, and 16/32-bit unsigned values.

Return-flow analysis treats an omitted `for` condition as true even when the loop has an initializer or increment expression. Such a loop without an escaping break or goto does not fall through; loops with an escape or an explicit condition retain the existing missing-return checks.

C11 and C17 admit `_Thread_local` through the existing LLVM TLS lowering. File-scope objects may use it alone or with `static`/`extern`; block-scope objects require `static` or `extern`. Storage specifiers can occur before or after the base type. Parameters, record members, functions, typedef combinations, automatic/register storage, duplicate TLS specifiers, and visible TLS/non-TLS redeclarations are rejected. Earlier language modes reject the standard spelling; GNU `__thread` remains available through its existing path.

The declarations bucket qualifies per-thread pointer state and initialized counters with two concurrent worker threads and a main thread, external object identity across translation units, and both mixed Clang/fisiCs directions. This local host qualification does not establish TLS runtime support on every target or full C11 conformance.

The existing `__clang__` compatibility advertisement has a string-valued companion `__clang_version__`: `"fisiCs <build version> (Clang compatibility)"`. It identifies the actual producer and supports adjacent string-literal concatenation; it does not claim a native Clang release or add Clang numeric-version feature gates. Command-line `-D` definitions still apply after builtins, and source `#undef`/redefinition retain their normal behavior.

The `va_arg` / `__builtin_va_arg` type operand uses the abstract-declarator parser, including pointer qualifiers, pointer typedefs, pointers to arrays, and function pointers. A named declarator is not a type-name and is rejected. The functions/calls regressions exercise pointer retrieval across translation units in both Clang/fisiCs directions on the qualified host; this parser repair does not introduce a new varargs ABI or expand target support.

The GNU `__int128` spelling, with `signed` or `unsigned`, maps to the existing signed/unsigned128-bit integer carriers. On the qualified64-bit host, these types have16-byte size/alignment, matching the emitted LLVM `i128:128` layout. Declaration tests cover high-bit signedness, integer casts, shifts, multiplication, division, unsigned wrapping, ceiling division with representable intermediates, record offsets and fixed-signature mixed-Clang calls. Invalid `short`/`long` or mixed-sign specifiers are rejected. This qualification does not establish every target ABI,128-bit variadic calls, or arbitrary out-of-range physical-model inputs.

Array compound literals used as ordinary expressions decay to a pointer into their materialized storage. This includes pointer arguments such as `memcmp`, pointer initialization and assignment, and const element arrays. Address-of retains the whole-array pointer and `sizeof` retains the array extent. Stable initializers/layout regressions cover these paths and subsequent access within the enclosing block.

Ordinary assignment conversions retain the source integer signedness, including typedef aliases, when storing into wider integers or floating-point destinations. The expressions regression covers local, member, pointer and array-element destinations, high-bit unsigned values, signed controls and memory-loaded values.

The code-generation type of `va_arg` follows its explicit type operand, including pointer dereferences, indexing and record access. Nested integer arithmetic retains integer promotions and the width/signedness selected by the usual arithmetic conversions; a narrower unsigned operand does not turn a wider signed result into an unsigned value. Stable functions/calls and expressions regressions cover these cases.

Unnamed typedef parameters remain prototype parameters when a trailing GNU attribute or assembly-name suffix follows the parameter list. The functions/calls regression covers typedef aliases, multiple parameters, suffix combinations, and ordinary K&R identifier-list controls. This classification repair does not add assembly symbol remapping.

Inline struct and union definitions in member declarations are analyzed in the enclosing C scope, allowing later uses of those tags. Completeness follows the visible definition rather than a context-wide layout cache, so a nested tag declared inside a block does not become visible after that block. Declaration regressions cover nested pointer/value/array members, local tags, out-of-scope use, and conflicting definitions.

Plain assignment accepts function-pointer null constants in integer-zero form or as an integer constant expression equal to zero cast to unqualified `void *`, including system `NULL`. It does not treat a stored void pointer, a nonzero value, or a typed object-pointer zero as a null pointer constant. Function/object pointer compatibility distinguishes the immediate pointee while retaining typedef and function-designator decay handling. Expression regressions cover local, member, array and dereferenced assignments, invalid conversions, and callback storage through an object pointer.

An initialized array definition completes an earlier compatible `extern` array declaration after its bound is inferred. Later `sizeof` expressions and static counts see the completed bound; a later incomplete redeclaration does not erase it. `sizeof` before completion, permanently incomplete arrays, and conflicting explicit bounds remain errors. Stable initializers/layout controls cover record arrays, designated sparse arrays, and string arrays.

The GNU counter builtins `__atomic_load_n`, `__atomic_fetch_add`, and `__atomic_compare_exchange_n` support integer objects of 8, 16, 32, and 64 bits (excluding `_Bool`). They use LLVM atomic load, read-modify-write, and compare-exchange instructions. Fetch-add returns the previous value. Failed compare-exchange writes the observed value through the expected pointer; success leaves that storage unchanged. Const objects may be loaded but not updated, and expected storage must be writable, non-volatile, and have matching width and signedness. Pointer-valued, floating, and 128-bit atomic objects are outside this bounded surface.

Constant memory orders are checked for valid range, load/failure restrictions, and failure strength relative to success. Runtime orders conservatively use sequential consistency (both CAS orders when either is dynamic); a runtime weak flag uses strong CAS, which is permitted for a weak request. Consume is conservatively lowered as acquire. GNU atomic accesses retain volatile semantics. The functions/calls bucket contains width, signedness, argument-evaluation, success/failure, and rejection controls. This does not introduce the remaining GNU atomic builtin family or establish lock-free support on every target.

`once` is an ordinary C identifier, including in declarations, member names, parameters, and macros. It is recognized contextually in `#pragma once`; include suppression and include-summary replay retain their existing behavior. This does not reserve a new language keyword.

In the supported C99, C11, and C17 modes, reaching the end of an `int`-compatible `main` returns zero. Return-flow analysis admits that standard exception, and existing code generation supplies the zero result. Explicit return and `_Exit` status values are unchanged. Ordinary non-void functions retain their missing-return check. This does not add general `_Noreturn` attribute propagation or name-based special treatment of exit functions.

File-scope struct initializers support brace elision into scalar array members, including multidimensional arrays. For example, `struct A { double values[2]; int tail; }; struct A a = {3, 4, 5};` initializes the two array elements and then the tail. Nested `{0}` initializes the array member without discarding other initialized fields in the enclosing global. Explicit braces and character-array strings keep their whole-subobject behavior; a following field designator ends elision. Stable runtime and rejection controls are in the initializers-layout bucket. This bounded correction is not a claim of complete aggregate-initializer conformance.
