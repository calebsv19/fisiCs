// SPDX-License-Identifier: Apache-2.0

#include "codegen_private.h"

#include "codegen_types.h"
#include "Syntax/literal_utils.h"
#include "Syntax/Expr/analyze_expr_internal.h"

#include <llvm-c/Core.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void cg_clear_function_pointer_metadata(ParsedType* type) {
    if (!type) return;
    if (type->fpParams) {
        for (size_t i = 0; i < type->fpParamCount; ++i) {
            parsedTypeFree(&type->fpParams[i]);
        }
        free(type->fpParams);
        type->fpParams = NULL;
    }
    type->fpParamCount = 0;
    type->isFunctionPointer = false;
}

static bool cg_parsed_type_has_pointer_layer(const ParsedType* type) {
    if (!type) return false;
    if (type->isFunctionPointer) return true;
    if (type->pointerDepth > 0) return true;
    for (size_t i = 0; i < type->derivationCount; ++i) {
        const TypeDerivation* deriv = parsedTypeGetDerivation(type, i);
        if (deriv && deriv->kind == TYPE_DERIVATION_POINTER) {
            return true;
        }
    }
    return false;
}
static const ParsedType* cg_builtin_signed_int_type(void) {
    static ParsedType type = {
        .kind = TYPE_PRIMITIVE,
        .primitiveType = TOKEN_INT,
        .pointerDepth = 0,
        .isUnsigned = false,
    };
    return &type;
}
static const ParsedType* cg_builtin_unsigned_int_type(void) {
    static ParsedType type = {
        .kind = TYPE_PRIMITIVE,
        .primitiveType = TOKEN_UNSIGNED,
        .pointerDepth = 0,
        .isUnsigned = true,
    };
    return &type;
}
static bool cg_literal_looks_float(const char* text) {
    if (!text) return false;
    bool isHex = text[0] == '0' && (text[1] == 'x' || text[1] == 'X');
    bool hasFloatMarker = false;
    for (const char* p = text; *p; ++p) {
        if (*p == '.') {
            hasFloatMarker = true;
        }
        if (!isHex && (*p == 'e' || *p == 'E')) {
            hasFloatMarker = true;
        }
        if (isHex && (*p == 'p' || *p == 'P')) {
            hasFloatMarker = true;
        }
    }
    if (hasFloatMarker) {
        return true;
    }
    size_t len = strlen(text);
    if (len > 0) {
        char last = text[len - 1];
        if (!isHex && (last == 'f' || last == 'F')) {
            return true;
        }
    }
    return false;
}
static ParsedType cg_make_float_literal_type(const char* text) {
    ParsedType t;
    memset(&t, 0, sizeof(t));
    t.kind = TYPE_PRIMITIVE;
    t.primitiveType = TOKEN_DOUBLE;
    FloatingLiteralSuffix suffix = parse_floating_literal_suffix(text);
    bool hasImag = suffix.imaginary;
    bool isFloat = suffix.precisionSuffix == 'f' || suffix.precisionSuffix == 'F';
    bool isLong = suffix.precisionSuffix == 'l' || suffix.precisionSuffix == 'L';
    if (isFloat) {
        t.primitiveType = TOKEN_FLOAT;
    } else {
        t.primitiveType = TOKEN_DOUBLE;
        if (isLong) {
            t.isLong = true;
        }
    }
    t.isComplex = hasImag;
    t.isImaginary = hasImag;
    return t;
}
static ParsedType cg_make_int_literal_type(CodegenContext* ctx, const char* text) {
    ParsedType t;
    memset(&t, 0, sizeof(t));
    t.kind = TYPE_PRIMITIVE;
    t.primitiveType = TOKEN_INT;

    IntegerLiteralInfo info;
    const TargetLayout* tl = cg_context_get_target_layout(ctx);
    unsigned intBits = (unsigned)((tl && tl->intBits) ? tl->intBits : 32);
    if (parse_integer_literal_info(text, tl, &info) && info.ok) {
        t.isUnsigned = info.isUnsigned;
        if (info.bits > intBits) {
            t.primitiveType = TOKEN_LONG;
        }
    }
    return t;
}
static bool cg_binary_op_is_comparison(const char* op) {
    return op &&
           (strcmp(op, "==") == 0 ||
            strcmp(op, "!=") == 0 ||
            strcmp(op, "<") == 0 ||
            strcmp(op, "<=") == 0 ||
            strcmp(op, ">") == 0 ||
            strcmp(op, ">=") == 0);
}
static bool cg_named_type_is_builtin_int128(const ParsedType* type, bool* outIsUnsigned) {
    if (!type || type->kind != TYPE_NAMED || !type->userTypeName) {
        return false;
    }
    if (strcmp(type->userTypeName, "__int128_t") == 0 ||
        strcmp(type->userTypeName, "__int128") == 0) {
        if (outIsUnsigned) *outIsUnsigned = false;
        return true;
    }
    if (strcmp(type->userTypeName, "__uint128_t") == 0 ||
        strcmp(type->userTypeName, "__uint128") == 0) {
        if (outIsUnsigned) *outIsUnsigned = true;
        return true;
    }
    return false;
}
static bool cg_parsed_type_is_pointer(const ParsedType* type) {
    if (!type) return false;
    if (type->isFunctionPointer) return true;
    return type->pointerDepth > 0;
}
/* Preserve array decay in the result of pointer arithmetic, including a
 * second offset applied after the original array operand is no longer visible. */
static const ParsedType* cg_pointer_arithmetic_result_type(const ParsedType* type) {
    if (!parsedTypeIsDirectArray(type)) return type;
    static ParsedType slots[4];
    static unsigned index;
    ParsedType decayed = parsedTypeClone(type);
    parsedTypeAdjustArrayParameter(&decayed);
    ParsedType* slot = &slots[index++ % 4];
    parsedTypeFree(slot);
    *slot = decayed;
    return slot;
}

static bool cg_named_type_has_surface_derivations(const ParsedType* type);
static const ParsedType* cg_resolve_typedef_parsed(CodegenContext* ctx, const ParsedType* type) {
    if (!ctx || !type || type->kind != TYPE_NAMED || !type->userTypeName) {
        return type;
    }
    if (cg_named_type_has_surface_derivations(type)) {
        return type;
    }
    const ParsedType* scoped = cg_scope_lookup_typedef(ctx->currentScope, type->userTypeName);
    if (scoped) {
        return scoped;
    }
    CGTypeCache* cache = cg_context_get_type_cache(ctx);
    if (!cache) return type;
    CGNamedLLVMType* info = cg_type_cache_get_typedef_info(cache, type->userTypeName);
    if (info) {
        return &info->parsedType;
    }
    {
        const SemanticModel* model = cg_context_get_semantic_model(ctx);
        if (model) {
            const Symbol* sym = semanticModelLookupGlobal(model, type->userTypeName);
            if (sym && sym->kind == SYMBOL_TYPEDEF) {
                return &sym->type;
            }
        }
    }
    return type;
}
static const ParsedType* cg_resolve_typedef_chain(CodegenContext* ctx, const ParsedType* type) {
    const ParsedType* current = type;
    int guard = 0;
    while (current &&
           current->kind == TYPE_NAMED &&
           !cg_named_type_has_surface_derivations(current) &&
           guard < 64) {
        const ParsedType* next = cg_resolve_typedef_parsed(ctx, current);
        if (!next || next == current) {
            break;
        }
        current = next;
        guard++;
    }
    return current ? current : type;
}
static bool cg_named_type_has_surface_derivations(const ParsedType* type) {
    if (!type || type->kind != TYPE_NAMED) {
        return false;
    }
    return type->derivationCount > 0 || type->pointerDepth > 0 || type->isFunctionPointer;
}

static const ParsedType* cg_resolve_call_surface_type(CodegenContext* ctx, const ParsedType* type) {
    if (cg_named_type_has_surface_derivations(type)) {
        return type;
    }
    return cg_resolve_typedef_chain(ctx, type);
}

static bool cg_aggregate_type_contains_union_inner(CodegenContext* ctx,
                                                   const ParsedType* parsed,
                                                   LLVMTypeRef llvmType,
                                                   unsigned depth) {
    if (!ctx || depth > 32) {
        return false;
    }

    const ParsedType* resolved = parsed ? cg_resolve_typedef_chain(ctx, parsed) : NULL;
    if (resolved) {
        if (resolved->pointerDepth > 0 || resolved->isFunctionPointer) {
            return false;
        }
        if (resolved->kind == TYPE_UNION || resolved->tag == TAG_UNION) {
            return true;
        }
        if (resolved->inlineStructOrUnionDef) {
            ASTNode* def = resolved->inlineStructOrUnionDef;
            if (def->type == AST_UNION_DEFINITION) {
                return true;
            }
            if (def->type == AST_STRUCT_DEFINITION) {
                for (size_t f = 0; f < def->structDef.fieldCount; ++f) {
                    ASTNode* fieldDecl = def->structDef.fields ? def->structDef.fields[f] : NULL;
                    if (!fieldDecl || fieldDecl->type != AST_VARIABLE_DECLARATION) {
                        continue;
                    }
                    for (size_t v = 0; v < fieldDecl->varDecl.varCount; ++v) {
                        const ParsedType* fieldParsed = astVarDeclTypeAt(fieldDecl, v);
                        if (cg_aggregate_type_contains_union_inner(ctx,
                                                                   fieldParsed,
                                                                   NULL,
                                                                   depth + 1u)) {
                            return true;
                        }
                    }
                }
            }
        }
        if (!llvmType &&
            (resolved->kind == TYPE_STRUCT || resolved->kind == TYPE_UNION ||
             resolved->tag == TAG_STRUCT || resolved->tag == TAG_UNION)) {
            llvmType = cg_type_from_parsed(ctx, resolved);
        }
    }

    for (size_t i = 0; i < ctx->structInfoCount; ++i) {
        const StructInfo* info = &ctx->structInfos[i];
        bool matches = false;
        if (llvmType && info->llvmType == llvmType) {
            matches = true;
        } else if (resolved && resolved->userTypeName && info->name &&
                   strcmp(resolved->userTypeName, info->name) == 0) {
            matches = true;
        }
        if (!matches) {
            continue;
        }
        if (info->isUnion) {
            return true;
        }
        for (size_t f = 0; f < info->fieldCount; ++f) {
            const StructFieldInfo* field = &info->fields[f];
            if (cg_aggregate_type_contains_union_inner(ctx,
                                                       &field->parsedType,
                                                       field->type,
                                                       depth + 1u)) {
                return true;
            }
        }
        return false;
    }

    return false;
}

bool cg_aggregate_type_contains_union(CodegenContext* ctx,
                                      const ParsedType* parsed,
                                      LLVMTypeRef llvmType) {
    return cg_aggregate_type_contains_union_inner(ctx, parsed, llvmType, 0u);
}

static const ParsedType* cg_lookup_function_symbol_return_type(CodegenContext* ctx, ASTNode* callee) {
    if (!ctx || !callee || callee->type != AST_IDENTIFIER) {
        if (!ctx || !callee) {
            return NULL;
        }
        if (callee->type == AST_TERNARY_EXPRESSION) {
            const ParsedType* lhs =
                cg_lookup_function_symbol_return_type(ctx, callee->ternaryExpr.trueExpr);
            const ParsedType* rhs =
                cg_lookup_function_symbol_return_type(ctx, callee->ternaryExpr.falseExpr);
            if (lhs && rhs && parsedTypesStructurallyEqual(lhs, rhs)) {
                return lhs;
            }
        }
        return NULL;
    }
    const char* name = callee->valueNode.value;
    if (!name) {
        return NULL;
    }
    const SemanticModel* model = cg_context_get_semantic_model(ctx);
    if (!model) {
        return NULL;
    }
    const Symbol* sym = semanticModelLookupGlobal(model, name);
    if (!sym || sym->kind != SYMBOL_FUNCTION) {
        return NULL;
    }
    static ParsedType symbolReturnType;
    parsedTypeFree(&symbolReturnType);
    symbolReturnType = parsedTypeClone(&sym->type);
    if (symbolReturnType.kind == TYPE_INVALID) {
        parsedTypeFree(&symbolReturnType);
        return NULL;
    }
    cg_clear_function_pointer_metadata(&symbolReturnType);
    return &symbolReturnType;
}

static CGValueCategory cg_classify_parsed_type(const ParsedType* type) {
    if (!type) {
        return CG_VALUE_UNKNOWN;
    }

    if (cg_parsed_type_is_pointer(type)) {
        return CG_VALUE_POINTER;
    }

    switch (type->kind) {
        case TYPE_STRUCT:
        case TYPE_UNION:
            return CG_VALUE_AGGREGATE;
        case TYPE_ENUM:
            return (type->isUnsigned || (type->inlineEnumDef &&
                type->inlineEnumDef->enumDef.unsignedIntRepresentation))
                ? CG_VALUE_UNSIGNED_INT : CG_VALUE_SIGNED_INT;
        case TYPE_PRIMITIVE:
            switch (type->primitiveType) {
                case TOKEN_BOOL:
                    return CG_VALUE_BOOL;
                case TOKEN_FLOAT:
                case TOKEN_DOUBLE:
                    return CG_VALUE_FLOAT;
                case TOKEN_UNSIGNED:
                    return CG_VALUE_UNSIGNED_INT;
                case TOKEN_SIGNED:
                case TOKEN_INT:
                case TOKEN_LONG:
                case TOKEN_SHORT:
                case TOKEN_CHAR:
                    return type->isUnsigned ? CG_VALUE_UNSIGNED_INT : CG_VALUE_SIGNED_INT;
                default:
                    break;
            }
            if (type->isUnsigned) {
                return CG_VALUE_UNSIGNED_INT;
            }
            return CG_VALUE_SIGNED_INT;
        case TYPE_NAMED:
            {
                bool isUnsigned128 = false;
                if (cg_named_type_is_builtin_int128(type, &isUnsigned128)) {
                    return isUnsigned128 ? CG_VALUE_UNSIGNED_INT : CG_VALUE_SIGNED_INT;
                }
            }
            switch (type->tag) {
                case TAG_STRUCT:
                case TAG_UNION:
                    return CG_VALUE_AGGREGATE;
                case TAG_ENUM:
                    return CG_VALUE_SIGNED_INT;
                default:
                    break;
            }
            return type->isUnsigned ? CG_VALUE_UNSIGNED_INT : CG_VALUE_SIGNED_INT;
        case TYPE_INVALID:
        default:
            break;
    }

    if (type->isUnsigned) {
        return CG_VALUE_UNSIGNED_INT;
    }
    return CG_VALUE_SIGNED_INT;
}

static bool cg_is_unsigned_category(CGValueCategory category) {
    return category == CG_VALUE_UNSIGNED_INT || category == CG_VALUE_BOOL;
}

static bool cg_parsed_type_is_float_like(const ParsedType* type) {
    if (!type) {
        return false;
    }
    if (type->kind != TYPE_PRIMITIVE) {
        return false;
    }
    return type->primitiveType == TOKEN_FLOAT || type->primitiveType == TOKEN_DOUBLE;
}

static const ParsedType* cg_resolve_arithmetic_binary_type(CodegenContext* ctx,
                                                           const ParsedType* left,
                                                           const ParsedType* right) {
    static ParsedType mergedTypes[4];
    static int mergedIndex = 0;
    ParsedType* merged = NULL;

    if (!left) return right;
    if (!right) return left;

    /* Preserve the usual integer conversion in the type of a nested result.
     * An unsigned narrow operand does not make a wider signed result unsigned. */
    const ParsedType* lresolved = cg_resolve_typedef_chain(ctx, left);
    const ParsedType* rresolved = cg_resolve_typedef_chain(ctx, right);
    LLVMTypeRef ltype = cg_type_from_parsed(ctx, lresolved);
    LLVMTypeRef rtype = cg_type_from_parsed(ctx, rresolved);
    if (ltype && rtype && LLVMGetTypeKind(ltype) == LLVMIntegerTypeKind &&
        LLVMGetTypeKind(rtype) == LLVMIntegerTypeKind) {
        unsigned intBits = LLVMGetIntTypeWidth(
            cg_type_from_parsed(ctx, cg_builtin_signed_int_type()));
        unsigned lbits = LLVMGetIntTypeWidth(ltype), rbits = LLVMGetIntTypeWidth(rtype);
        const ParsedType* lp = lbits < intBits ? cg_builtin_signed_int_type() : lresolved;
        const ParsedType* rp = rbits < intBits ? cg_builtin_signed_int_type() : rresolved;
        if (lbits < intBits) lbits = intBits;
        if (rbits < intBits) rbits = intBits;
        if (lbits != rbits) return lbits > rbits ? lp : rp;
        return cg_is_unsigned_category(cg_classify_parsed_type(lp)) ? lp : rp;
    }

    if (!cg_parsed_type_is_float_like(left) || !cg_parsed_type_is_float_like(right)) {
        CGValueCategory lcat = cg_classify_parsed_type(left);
        CGValueCategory rcat = cg_classify_parsed_type(right);
        if (cg_is_unsigned_category(lcat)) return left;
        if (cg_is_unsigned_category(rcat)) return right;
        return left;
    }

    merged = &mergedTypes[mergedIndex];
    mergedIndex = (mergedIndex + 1) % 4;
    parsedTypeFree(merged);
    *merged = parsedTypeClone(left);
    if (merged->kind == TYPE_INVALID) {
        return left;
    }

    if (right->isLong) {
        merged->isLong = true;
        merged->primitiveType = TOKEN_DOUBLE;
    } else if (!merged->isLong &&
               (right->primitiveType == TOKEN_DOUBLE || merged->primitiveType == TOKEN_DOUBLE)) {
        merged->primitiveType = TOKEN_DOUBLE;
    } else {
        merged->primitiveType = TOKEN_FLOAT;
    }

    if (left->isComplex || right->isComplex || left->isImaginary || right->isImaginary) {
        merged->isComplex = true;
        merged->isImaginary = false;
    }

    return merged;
}

static bool cg_kind_is_float(LLVMTypeKind kind) {
    switch (kind) {
        case LLVMHalfTypeKind:
        case LLVMFloatTypeKind:
        case LLVMDoubleTypeKind:
        case LLVMFP128TypeKind:
        case LLVMX86_FP80TypeKind:
            return true;
        default:
            return false;
    }
}

static unsigned cg_float_rank(LLVMTypeKind kind) {
    switch (kind) {
        case LLVMHalfTypeKind: return 1;
        case LLVMFloatTypeKind: return 2;
        case LLVMDoubleTypeKind: return 3;
        case LLVMX86_FP80TypeKind: return 4;
        case LLVMFP128TypeKind: return 5;
        default: return 0;
    }
}

static bool cg_should_treat_as_unsigned(CodegenContext* ctx,
                                        const ParsedType* parsedType,
                                        LLVMTypeRef llvmType) {
    if (parsedType) {
        const ParsedType* resolved = cg_resolve_typedef_chain(ctx, parsedType);
        CGValueCategory category = cg_classify_parsed_type(resolved ? resolved : parsedType);
        return cg_is_unsigned_category(category);
    }

    LLVMTypeKind kind = LLVMGetTypeKind(llvmType);
    if (kind == LLVMIntegerTypeKind && LLVMGetIntTypeWidth(llvmType) == 1) {
        return true;
    }
    return false;
}

LLVMTypeRef cg_merge_types_for_phi(CodegenContext* ctx,
                                   const ParsedType* a,
                                   const ParsedType* b,
                                   LLVMValueRef aVal,
                                   LLVMValueRef bVal) {
    if (!ctx) return NULL;
    if (aVal && bVal) {
        LLVMTypeRef aTy = LLVMTypeOf(aVal);
        LLVMTypeRef bTy = LLVMTypeOf(bVal);
        LLVMTypeKind aKind = aTy ? LLVMGetTypeKind(aTy) : LLVMVoidTypeKind;
        LLVMTypeKind bKind = bTy ? LLVMGetTypeKind(bTy) : LLVMVoidTypeKind;
        bool aFloat = cg_kind_is_float(aKind);
        bool bFloat = cg_kind_is_float(bKind);
        if (aFloat || bFloat) {
            unsigned aRank = cg_float_rank(aKind);
            unsigned bRank = cg_float_rank(bKind);
            if (aRank >= bRank) {
                return aTy ? aTy : bTy;
            }
            return bTy ? bTy : aTy;
        }
        if (aTy && bTy &&
            aKind == LLVMIntegerTypeKind &&
            bKind == LLVMIntegerTypeKind) {
            unsigned aBits = LLVMGetIntTypeWidth(aTy);
            unsigned bBits = LLVMGetIntTypeWidth(bTy);
            return (aBits >= bBits) ? aTy : bTy;
        }
    }
    if (!a && !b) {
        if (aVal) return LLVMTypeOf(aVal);
        if (bVal) return LLVMTypeOf(bVal);
        return NULL;
    }
    if (!a) return bVal ? LLVMTypeOf(bVal) : NULL;
    if (!b) return aVal ? LLVMTypeOf(aVal) : NULL;
    CGValueCategory aCat = cg_classify_parsed_type(a);
    CGValueCategory bCat = cg_classify_parsed_type(b);
    if (cg_is_unsigned_category(aCat) && !cg_is_unsigned_category(bCat)) {
        return LLVMTypeOf(aVal);
    }
    if (cg_is_unsigned_category(bCat) && !cg_is_unsigned_category(aCat)) {
        return LLVMTypeOf(bVal);
    }
    return LLVMTypeOf(aVal);
}

static LLVMIntPredicate cg_select_signed_pred(const char* op) {
    if (strcmp(op, "==") == 0) return LLVMIntEQ;
    if (strcmp(op, "!=") == 0) return LLVMIntNE;
    if (strcmp(op, "<") == 0) return LLVMIntSLT;
    if (strcmp(op, "<=") == 0) return LLVMIntSLE;
    if (strcmp(op, ">") == 0) return LLVMIntSGT;
    if (strcmp(op, ">=") == 0) return LLVMIntSGE;
    return LLVMIntEQ;
}

static LLVMIntPredicate cg_select_unsigned_pred(const char* op) {
    if (strcmp(op, "==") == 0) return LLVMIntEQ;
    if (strcmp(op, "!=") == 0) return LLVMIntNE;
    if (strcmp(op, "<") == 0) return LLVMIntULT;
    if (strcmp(op, "<=") == 0) return LLVMIntULE;
    if (strcmp(op, ">") == 0) return LLVMIntUGT;
    if (strcmp(op, ">=") == 0) return LLVMIntUGE;
    return LLVMIntEQ;
}

/* va_arg is a type-directed builtin, not an ordinary declared function. */
static const ParsedType* cg_va_arg_result_type(ASTNode* node) {
    if (!node || node->type != AST_FUNCTION_CALL) return NULL;
    ASTNode* callee = node->functionCall.callee;
    if (callee && callee->type == AST_IDENTIFIER && callee->valueNode.value &&
        (strcmp(callee->valueNode.value, "__builtin_va_arg") == 0 ||
         strcmp(callee->valueNode.value, "va_arg") == 0) &&
        node->functionCall.argumentCount == 2 && node->functionCall.arguments[1] &&
        node->functionCall.arguments[1]->type == AST_PARSED_TYPE) {
        return &node->functionCall.arguments[1]->parsedTypeNode.parsed;
    }
    return NULL;
}

static const ParsedType* cg_gnu_atomic_result_type(CodegenContext* ctx, ASTNode* node) {
    if (!node || node->type != AST_FUNCTION_CALL ||
        !node->functionCall.callee || node->functionCall.callee->type != AST_IDENTIFIER ||
        node->functionCall.argumentCount == 0) return NULL;
    const char* name = node->functionCall.callee->valueNode.value;
    if (!name || (strcmp(name, "__atomic_load_n") != 0 &&
                  strcmp(name, "__atomic_fetch_add") != 0)) return NULL;
    const ParsedType* pointer = cg_resolve_expression_type(ctx, node->functionCall.arguments[0]);
    pointer = cg_resolve_typedef_chain(ctx, pointer);
    ParsedType target = parsedTypePointerTargetType(pointer);
    const ParsedType* resolved = cg_resolve_typedef_chain(ctx, &target);
    ParsedType next = parsedTypeClone(resolved);
    parsedTypeFree(&target);
    next.isConst = next.isVolatile = next.isRestrict = false;
    static ParsedType result;
    parsedTypeFree(&result);
    result = next;
    return result.kind == TYPE_INVALID ? NULL : &result;
}

/* Use the field's range for operators, preserving its declared signedness
 * for the actual load and extension of the extracted field value. */
static const ParsedType* cg_promoted_operand_type(CodegenContext* ctx, ASTNode* node) {
    if (node && (node->type == AST_POINTER_ACCESS || node->type == AST_DOT_ACCESS) &&
        node->memberAccess.promotesToInt)
        return cg_builtin_signed_int_type();
    return cg_resolve_expression_type(ctx, node);
}

const ParsedType* cg_resolve_expression_type(CodegenContext* ctx, ASTNode* node) {
    if (!ctx || !node) return NULL;
    switch (node->type) {
        case AST_IDENTIFIER: {
            const char* name = node->valueNode.value;
            if (!name) {
                fprintf(stderr, "Error: identifier missing name during type resolution (line %d)\n", node->line);
                return NULL;
            }
            NamedValue* entry = cg_scope_lookup(ctx->currentScope, name);
            if (getenv("DEBUG_PTR_ARITH")) {
                fprintf(stderr,
                        "[ptr-arith] resolve ident '%s' entry=%p parsed=%p\n",
                        name,
                        (void*)entry,
                        (void*)(entry ? entry->parsedType : NULL));
            }
            if (entry && entry->parsedType) {
                return cg_resolve_typedef_chain(ctx, entry->parsedType);
            }
            const SemanticModel* model = cg_context_get_semantic_model(ctx);
            if (model) {
                const Symbol* sym = semanticModelLookupGlobal(model, name);
                if (sym) {
                    return cg_resolve_typedef_chain(ctx, &sym->type);
                }
            }
            return NULL;
        }
        case AST_NUMBER_LITERAL:
            if (cg_literal_looks_float(node->valueNode.value)) {
                static ParsedType litTypes[4];
                static int litIndex = 0;
                ParsedType* slot = &litTypes[litIndex];
                litIndex = (litIndex + 1) % 4;
                parsedTypeFree(slot);
                *slot = cg_make_float_literal_type(node->valueNode.value);
                return slot;
            }
            {
                static ParsedType litTypes[4];
                static int litIndex = 0;
                ParsedType* slot = &litTypes[litIndex];
                litIndex = (litIndex + 1) % 4;
                parsedTypeFree(slot);
                *slot = cg_make_int_literal_type(ctx, node->valueNode.value);
                return slot;
            }
        case AST_CHAR_LITERAL:
            return cg_builtin_signed_int_type();
        case AST_SIZEOF:
        case AST_ALIGNOF:
            return cg_builtin_unsigned_int_type();
        case AST_CAST_EXPRESSION:
            return &node->castExpr.castType;
        case AST_ASSIGNMENT:
            return cg_resolve_expression_type(ctx, node->assignment.target);
        case AST_TERNARY_EXPRESSION: {
            const ParsedType* tType = cg_promoted_operand_type(ctx, node->ternaryExpr.trueExpr);
            const ParsedType* fType = cg_promoted_operand_type(ctx, node->ternaryExpr.falseExpr);
            if (node->ternaryExpr.integerResultBits)
                return cg_resolve_arithmetic_binary_type(ctx, tType, fType);
            if (!tType && !fType) return NULL;
            if (!tType) return fType;
            if (!fType) return tType;
            CGValueCategory tCat = cg_classify_parsed_type(tType);
            CGValueCategory fCat = cg_classify_parsed_type(fType);
            if (cg_is_unsigned_category(tCat)) return tType;
            if (cg_is_unsigned_category(fCat)) return fType;
            return tType;
        }
        case AST_BINARY_EXPRESSION: {
            const char* op = node->expr.op;
            if (!op) return NULL;
            if (strcmp(op, "&&") == 0 || strcmp(op, "||") == 0 || cg_binary_op_is_comparison(op)) {
                return cg_builtin_signed_int_type();
            }
            const ParsedType* left = cg_promoted_operand_type(ctx, node->expr.left);
            if (!strcmp(op, "<<") || !strcmp(op, ">>"))
                return cg_resolve_arithmetic_binary_type(ctx, left, cg_builtin_signed_int_type());
            const ParsedType* right = cg_promoted_operand_type(ctx, node->expr.right);
            if ((strcmp(op, "+") == 0 || strcmp(op, "-") == 0) && left &&
                (cg_parsed_type_is_pointer(left) || parsedTypeIsDirectArray(left))) {
                return cg_pointer_arithmetic_result_type(left);
            }
            if (strcmp(op, "+") == 0 && right &&
                (cg_parsed_type_is_pointer(right) || parsedTypeIsDirectArray(right))) {
                return cg_pointer_arithmetic_result_type(right);
            }
            return cg_resolve_arithmetic_binary_type(ctx, left, right);
        }
        case AST_COMPOUND_LITERAL:
            return &node->compoundLiteral.literalType;
        case AST_COMMA_EXPRESSION: {
            if (!node->commaExpr.expressions || node->commaExpr.exprCount == 0) {
                return NULL;
            }
            return cg_resolve_expression_type(ctx,
                                              node->commaExpr.expressions[node->commaExpr.exprCount - 1]);
        }
        case AST_UNARY_EXPRESSION: {
            const char* op = node->expr.op;
            if (!op) return cg_resolve_expression_type(ctx, node->expr.left);
            if (!strcmp(op, "+") || !strcmp(op, "-") || !strcmp(op, "~"))
                return cg_promoted_operand_type(ctx, node->expr.left);
            if (strcmp(op, "!") == 0) {
                return cg_builtin_signed_int_type();
            }
            if (strcmp(op, "*") == 0) {
                const ParsedType* operand = cg_resolve_expression_type(ctx, node->expr.left);
                ParsedType expandedOperand;
                memset(&expandedOperand, 0, sizeof(expandedOperand));
                expandedOperand.kind = TYPE_INVALID;
                const ParsedType* operandForTarget = operand;
                if (cg_expand_surface_typedef_parsed_type(ctx, operand, &expandedOperand)) {
                    operandForTarget = &expandedOperand;
                }
                if (operand &&
                    !cg_parsed_type_has_pointer_layer(operandForTarget) &&
                    parsedTypeIsDirectArray(operandForTarget)) {
                    static ParsedType arrayElement;
                    parsedTypeFree(&arrayElement);
                    arrayElement = parsedTypeArrayElementType(operandForTarget);
                    parsedTypeFree(&expandedOperand);
                    if (arrayElement.kind != TYPE_INVALID) {
                        return &arrayElement;
                    }
                    parsedTypeFree(&arrayElement);
                }
                ParsedType operandCopy = parsedTypeClone(operandForTarget);
                static ParsedType pointed;
                parsedTypeFree(&pointed);
                pointed = parsedTypePointerTargetType(&operandCopy);
                parsedTypeFree(&operandCopy);
                parsedTypeFree(&expandedOperand);
                if (pointed.kind != TYPE_INVALID) {
                    const ParsedType* resolvedPointed = cg_resolve_typedef_parsed_type(ctx, &pointed);
                    if (resolvedPointed && resolvedPointed != &pointed &&
                        resolvedPointed->kind != TYPE_INVALID) {
                        ParsedType resolvedCopy = parsedTypeClone(resolvedPointed);
                        parsedTypeFree(&pointed);
                        pointed = resolvedCopy;
                    }
                    return &pointed;
                }
                parsedTypeFree(&pointed);
                return operand;
            }
            if (strcmp(op, "&") == 0) {
                const ParsedType* operand = cg_resolve_expression_type(ctx, node->expr.left);
                static ParsedType addrType;
                parsedTypeFree(&addrType);
                addrType = parsedTypeClone(operand);
                if (addrType.kind != TYPE_INVALID) {
                    parsedTypeAddPointerDepth(&addrType, 1);
                    return &addrType;
                }
                return operand;
            }
            return cg_resolve_expression_type(ctx, node->expr.left);
        }
        case AST_POINTER_ACCESS:
        case AST_DOT_ACCESS:
        case AST_STRUCT_FIELD_ACCESS: {
            ASTNode* baseNode = (node->type == AST_STRUCT_FIELD_ACCESS)
                ? node->structFieldAccess.structInstance
                : node->memberAccess.base;
            const char* fieldName = (node->type == AST_STRUCT_FIELD_ACCESS)
                ? node->structFieldAccess.fieldName
                : node->memberAccess.field;
            const ParsedType* base = cg_resolve_expression_type(ctx, baseNode);
            if (!base) return NULL;
            ParsedType baseCopy = parsedTypeClone(base);
            if (node->type == AST_POINTER_ACCESS) {
                /* The left operand of -> undergoes array-to-pointer conversion.
                 * Keep its element type here, as the address emitter already does. */
                ParsedType target = parsedTypeIsDirectArray(&baseCopy)
                    ? parsedTypeArrayElementType(&baseCopy)
                    : parsedTypePointerTargetType(&baseCopy);
                parsedTypeFree(&baseCopy);
                baseCopy = target;
            }
            const ParsedType* structParsed = &baseCopy;
            if (baseCopy.kind == TYPE_NAMED) {
                structParsed = cg_resolve_typedef_parsed(ctx, &baseCopy);
            }
            if (structParsed &&
                (structParsed->kind == TYPE_STRUCT || structParsed->kind == TYPE_UNION) &&
                structParsed->userTypeName) {
                CGTypeCache* cache = cg_context_get_type_cache(ctx);
                CGStructLLVMInfo* info = cache
                    ? cg_type_cache_get_struct_info(cache, structParsed->userTypeName)
                    : NULL;
                if (info && fieldName) {
                    for (size_t i = 0; i < info->fieldCount; ++i) {
                        if (info->fields[i].name &&
                            fieldName &&
                            strcmp(info->fields[i].name, fieldName) == 0) {
                            parsedTypeFree(&baseCopy);
                            return &info->fields[i].parsedType;
                        }
                    }
                }
                if (ctx && ctx->semanticModel && fieldName) {
                    CompilerContext* cctx = semanticModelGetContext(ctx->semanticModel);
                    CCTagKind tagKind = (structParsed->kind == TYPE_UNION) ? CC_TAG_UNION : CC_TAG_STRUCT;
                    ASTNode* def = cctx ? cc_tag_definition(cctx, tagKind, structParsed->userTypeName) : NULL;
                    if (def && (def->type == AST_STRUCT_DEFINITION || def->type == AST_UNION_DEFINITION)) {
                        for (size_t f = 0; f < def->structDef.fieldCount; ++f) {
                            ASTNode* fieldDecl = def->structDef.fields ? def->structDef.fields[f] : NULL;
                            if (!fieldDecl || fieldDecl->type != AST_VARIABLE_DECLARATION) continue;
                            for (size_t v = 0; v < fieldDecl->varDecl.varCount; ++v) {
                                ASTNode* nameNode = fieldDecl->varDecl.varNames[v];
                                const char* declFieldName = (nameNode && nameNode->type == AST_IDENTIFIER)
                                    ? nameNode->valueNode.value
                                    : NULL;
                                if (declFieldName && strcmp(declFieldName, fieldName) == 0) {
                                    parsedTypeFree(&baseCopy);
                                    return astVarDeclTypeAt(fieldDecl, v);
                                }
                            }
                        }
                    }
                }
            }
            if (structParsed && fieldName && ctx->semanticModel) {
                Scope* semanticScope = semanticModelGetGlobalScope(ctx->semanticModel);
                if (semanticScope) {
                    TypeInfo baseInfo = typeInfoFromParsedType(structParsed, semanticScope);
                    const ParsedType* resolvedField =
                        analyzeExprLookupFieldType(&baseInfo, fieldName, semanticScope);
                    if (resolvedField) {
                        parsedTypeFree(&baseCopy);
                        return resolvedField;
                    }
                }
            }
            if (structParsed && fieldName && structParsed->inlineStructOrUnionDef) {
                ASTNode* def = structParsed->inlineStructOrUnionDef;
                if (def && (def->type == AST_STRUCT_DEFINITION || def->type == AST_UNION_DEFINITION)) {
                    for (size_t f = 0; f < def->structDef.fieldCount; ++f) {
                        ASTNode* fieldDecl = def->structDef.fields ? def->structDef.fields[f] : NULL;
                        if (!fieldDecl || fieldDecl->type != AST_VARIABLE_DECLARATION) continue;
                        for (size_t v = 0; v < fieldDecl->varDecl.varCount; ++v) {
                            ASTNode* nameNode = fieldDecl->varDecl.varNames[v];
                            const char* declFieldName = (nameNode && nameNode->type == AST_IDENTIFIER)
                                ? nameNode->valueNode.value
                                : NULL;
                            if (declFieldName && strcmp(declFieldName, fieldName) == 0) {
                                parsedTypeFree(&baseCopy);
                                return astVarDeclTypeAt(fieldDecl, v);
                            }
                        }
                    }
                }
            }
            parsedTypeFree(&baseCopy);
            return base;
        }
        case AST_POINTER_DEREFERENCE: {
            const ParsedType* base = cg_resolve_expression_type(ctx, node->pointerDeref.pointer);
            ParsedType expandedBase;
            memset(&expandedBase, 0, sizeof(expandedBase));
            expandedBase.kind = TYPE_INVALID;
            const ParsedType* baseForTarget = base;
            if (cg_expand_surface_typedef_parsed_type(ctx, base, &expandedBase)) {
                baseForTarget = &expandedBase;
            }
            static ParsedType pointed;
            parsedTypeFree(&pointed);
            pointed = parsedTypePointerTargetType(baseForTarget);
            parsedTypeFree(&expandedBase);
            if (pointed.kind != TYPE_INVALID) {
                const ParsedType* resolvedPointed = cg_resolve_typedef_parsed_type(ctx, &pointed);
                if (resolvedPointed && resolvedPointed != &pointed &&
                    resolvedPointed->kind != TYPE_INVALID) {
                    ParsedType resolvedCopy = parsedTypeClone(resolvedPointed);
                    parsedTypeFree(&pointed);
                    pointed = resolvedCopy;
                }
                return &pointed;
            }
            parsedTypeFree(&pointed);
            return base;
        }
        case AST_FUNCTION_CALL: {
            ASTNode* callee = node->functionCall.callee;
            const ParsedType* builtinResult = cg_gnu_atomic_result_type(ctx, node);
            if (!builtinResult) builtinResult = cg_va_arg_result_type(node);
            if (builtinResult) return builtinResult;
            const ParsedType* symbolReturn = cg_lookup_function_symbol_return_type(ctx, callee);
            if (symbolReturn) {
                return symbolReturn;
            }
            const ParsedType* calleeType = cg_resolve_expression_type(ctx, callee);
            if (!calleeType && callee && callee->type == AST_IDENTIFIER) {
                const SemanticModel* model = cg_context_get_semantic_model(ctx);
                if (model) {
                    const Symbol* sym = semanticModelLookupGlobal(model, callee->valueNode.value);
                    if (sym) {
                        calleeType = &sym->type;
                    }
                }
            }
            const ParsedType* resolvedCallee = cg_resolve_call_surface_type(ctx, calleeType);
            static ParsedType retType;
            parsedTypeFree(&retType);
            retType = parsedTypeFunctionReturnType(resolvedCallee);
            if (retType.kind == TYPE_INVALID && resolvedCallee && resolvedCallee->isFunctionPointer) {
                ParsedType pointed = parsedTypePointerTargetType(resolvedCallee);
                if (pointed.kind != TYPE_INVALID) {
                    parsedTypeFree(&retType);
                    retType = pointed;
                } else {
                    parsedTypeFree(&pointed);
                }
            }
            cg_clear_function_pointer_metadata(&retType);
            if (retType.kind != TYPE_INVALID) {
                return &retType;
            }
            parsedTypeFree(&retType);
            return calleeType;
        }
        case AST_ARRAY_ACCESS: {
            const ParsedType* base = cg_resolve_expression_type(ctx, node->arrayAccess.array);
            static ParsedType cachedSlots[4];
            static int cachedIndex = 0;
            ParsedType* cached = &cachedSlots[cachedIndex];
            cachedIndex = (cachedIndex + 1) % 4;
            parsedTypeFree(cached);
            cached->kind = TYPE_INVALID;
            if (!base) return NULL;
            ParsedType expandedBase;
            memset(&expandedBase, 0, sizeof(expandedBase));
            expandedBase.kind = TYPE_INVALID;
            const ParsedType* baseForElement = base;
            if (cg_expand_surface_typedef_parsed_type(ctx, base, &expandedBase)) {
                baseForElement = &expandedBase;
            }
            const ParsedType* arraySurface = baseForElement;
            if (!parsedTypeIsDirectArray(arraySurface)) {
                arraySurface = cg_resolve_typedef_chain(ctx, baseForElement);
            }
            if (parsedTypeIsDirectArray(arraySurface)) {
                *cached = parsedTypeArrayElementType(arraySurface);
                const ParsedType* resolvedCached = cg_resolve_typedef_parsed_type(ctx, cached);
                if (resolvedCached && resolvedCached != cached && resolvedCached->kind != TYPE_INVALID) {
                    parsedTypeFree(cached);
                    *cached = parsedTypeClone(resolvedCached);
                }
                parsedTypeFree(&expandedBase);
                return cached;
            }
            const ParsedType* baseSurface = arraySurface;
            ParsedType pointed = parsedTypePointerTargetType(baseSurface ? baseSurface : base);
            parsedTypeFree(&expandedBase);
            if (pointed.kind != TYPE_INVALID) {
                const ParsedType* resolvedPointed = cg_resolve_typedef_chain(ctx, &pointed);
                if (resolvedPointed && resolvedPointed != &pointed) {
                    *cached = parsedTypeClone(resolvedPointed);
                    parsedTypeFree(&pointed);
                } else {
                    *cached = pointed;
                }
                return cached;
            }
            parsedTypeFree(&pointed);
            return NULL;
        }
        default:
            break;
    }
    return NULL;
}

const ParsedType* cg_refine_function_call_result_type(CodegenContext* ctx, ASTNode* callNode) {
    if (!ctx || !callNode || callNode->type != AST_FUNCTION_CALL) {
        return NULL;
    }
    const ParsedType* builtinResult = cg_gnu_atomic_result_type(ctx, callNode);
    if (!builtinResult) builtinResult = cg_va_arg_result_type(callNode);
    if (builtinResult) return builtinResult;
    const ParsedType* symbolReturn =
        cg_lookup_function_symbol_return_type(ctx, callNode->functionCall.callee);
    if (symbolReturn) {
        return symbolReturn;
    }
    const ParsedType* calleeType = cg_resolve_expression_type(ctx, callNode->functionCall.callee);
    if (!calleeType) {
        return NULL;
    }
    const ParsedType* resolvedCallee = cg_resolve_call_surface_type(ctx, calleeType);

    static ParsedType refined;
    parsedTypeFree(&refined);
    refined = parsedTypeFunctionReturnType(resolvedCallee);
    if (refined.kind == TYPE_INVALID && resolvedCallee && resolvedCallee->isFunctionPointer) {
        ParsedType pointed = parsedTypePointerTargetType(resolvedCallee);
        if (pointed.kind != TYPE_INVALID) {
            parsedTypeFree(&refined);
            refined = pointed;
        } else {
            parsedTypeFree(&pointed);
        }
    }
    cg_clear_function_pointer_metadata(&refined);
    if (refined.kind == TYPE_INVALID) {
        parsedTypeFree(&refined);
        return NULL;
    }

    size_t funcDerivs = parsedTypeCountDerivationsOfKind(&refined, TYPE_DERIVATION_FUNCTION);
    size_t ptrDerivs = parsedTypeCountDerivationsOfKind(&refined, TYPE_DERIVATION_POINTER);
    if (funcDerivs > 0 && ptrDerivs == 0 && refined.pointerDepth == 0) {
        ParsedType next = parsedTypeFunctionReturnType(&refined);
        if (next.kind != TYPE_INVALID) {
            parsedTypeFree(&refined);
            refined = next;
        } else {
            parsedTypeFree(&next);
        }
    }

    return &refined;
}

bool cg_expression_is_unsigned(CodegenContext* ctx, ASTNode* node) {
    const ParsedType* type = cg_resolve_expression_type(ctx, node);
    if (type) {
        const ParsedType* resolved = cg_resolve_typedef_chain(ctx, type);
        CGValueCategory cat = cg_classify_parsed_type(resolved);
        return cg_is_unsigned_category(cat);
    }
    return false;
}

LLVMIntPredicate cg_select_int_predicate(const char* op, bool preferUnsigned) {
    if (preferUnsigned) {
        return cg_select_unsigned_pred(op ? op : "==");
    }
    return cg_select_signed_pred(op ? op : "==");
}

LLVMValueRef cg_build_truthy(CodegenContext* ctx,
                             LLVMValueRef value,
                             const ParsedType* parsedType,
                             const char* nameHint) {
    if (!ctx || !value) {
        return NULL;
    }

    const char* finalName = nameHint ? nameHint : "truthy";
    CGValueCategory category = cg_classify_parsed_type(parsedType);
    LLVMTypeRef valueType = LLVMTypeOf(value);

    switch (category) {
        case CG_VALUE_POINTER:
            if (LLVMGetTypeKind(valueType) == LLVMPointerTypeKind) {
                LLVMValueRef nullPtr = LLVMConstPointerNull(valueType);
                return LLVMBuildICmp(ctx->builder, LLVMIntNE, value, nullPtr, finalName);
            }
            break;
        case CG_VALUE_BOOL:
            if (LLVMGetTypeKind(valueType) == LLVMIntegerTypeKind &&
                LLVMGetIntTypeWidth(valueType) == 1) {
                return value;
            }
            break;
        case CG_VALUE_FLOAT: {
            if (LLVMGetTypeKind(valueType) == LLVMFloatTypeKind ||
                LLVMGetTypeKind(valueType) == LLVMDoubleTypeKind ||
                LLVMGetTypeKind(valueType) == LLVMFP128TypeKind ||
                LLVMGetTypeKind(valueType) == LLVMHalfTypeKind) {
                LLVMValueRef zero = LLVMConstNull(valueType);
                return LLVMBuildFCmp(ctx->builder, LLVMRealUNE, value, zero, finalName);
            }
            break;
        }
        case CG_VALUE_UNSIGNED_INT:
        case CG_VALUE_SIGNED_INT:
        case CG_VALUE_UNKNOWN:
        case CG_VALUE_AGGREGATE:
        default:
            break;
    }

    LLVMTypeRef kindType = valueType;
    if (LLVMGetTypeKind(kindType) == LLVMIntegerTypeKind) {
        LLVMValueRef zero = LLVMConstInt(kindType, 0, 0);
        return LLVMBuildICmp(ctx->builder, LLVMIntNE, value, zero, finalName);
    }

    if (LLVMGetTypeKind(kindType) == LLVMPointerTypeKind) {
        LLVMValueRef nullPtr = LLVMConstPointerNull(kindType);
        return LLVMBuildICmp(ctx->builder, LLVMIntNE, value, nullPtr, finalName);
    }

    if (LLVMGetTypeKind(kindType) == LLVMFloatTypeKind ||
        LLVMGetTypeKind(kindType) == LLVMDoubleTypeKind ||
        LLVMGetTypeKind(kindType) == LLVMFP128TypeKind ||
        LLVMGetTypeKind(kindType) == LLVMHalfTypeKind) {
        LLVMValueRef zero = LLVMConstNull(kindType);
        return LLVMBuildFCmp(ctx->builder, LLVMRealUNE, value, zero, finalName);
    }

    return value;
}
