// SPDX-License-Identifier: Apache-2.0

#include "Extensions/Units/units_expr_semantics.h"
#include "Extensions/Units/units_store_flow.h"

#include "AST/ast_node.h"
#include "Compiler/compiler_context.h"
#include "Extensions/extension_diagnostics.h"
#include "Extensions/Units/units_call_semantics.h"
#include "Extensions/Units/units_math_semantics.h"
#include "Extensions/Units/units_access_semantics.h"
#include "Extensions/Units/units_return_semantics.h"
#include "Extensions/extension_units_call_contracts.h"
#include "Extensions/extension_units_expr_bindings.h"
#include "Extensions/extension_units_expr_table.h"
#include "Extensions/extension_units_view.h"
#include "Extensions/Units/units_conversion.h"
#include "Extensions/Units/units_initializer_semantics.h"
#include "Extensions/Units/units_literal_semantics.h"
#include "Syntax/const_eval.h"
#include "Syntax/scope.h"
#include "Syntax/type_checker.h"

#include <stdlib.h>
#include <string.h>

static void walk_expr_results(ASTNode* node, CompilerContext* ctx);
static bool node_is_explicit_units_convert_call(const ASTNode* node);
static bool type_info_is_record(const TypeInfo* info);
static ASTNode* resolve_units_record_definition(const ParsedType* parsedType,
                                                const TypeInfo* info,
                                                CompilerContext* ctx);
static bool lookup_units_record_field(ASTNode* recordDef,
                                      const char* fieldName,
                                      size_t positionalIndex,
                                      ASTNode** outFieldDecl,
                                      const ParsedType** outFieldType);

typedef struct UnitsPointerAlias {
    const ASTNode* declaration;
    bool mayChange;
    bool scalarReadKnown;
    bool rowOriginKnown;
    bool erasesPointeeType;
    bool addressTaken;
    bool mayHaveEscapedOnBackedge;
    bool escaped;
    const FisicsUnitsAnnotation* annotation;
} UnitsPointerAlias;

typedef struct UnitsExprWalk {
    Scope* rootScope;
    ASTNode* currentFunction;
    UnitsPointerAlias* aliases;
    size_t aliasCount;
    size_t aliasCapacity;
} UnitsExprWalk;

static bool is_dimensionless_literal(const ASTNode* node) {
    return node && (node->type == AST_NUMBER_LITERAL || node->type == AST_CHAR_LITERAL);
}

static void record_dimensionless_literal(CompilerContext* ctx, ASTNode* node) {
    if (!ctx || !is_dimensionless_literal(node)) return;
    (void)fisics_extension_set_units_expr_result(ctx, node, fisics_dim_zero(), true);
}

static bool lookup_resolved_expr_metadata(CompilerContext* ctx,
                                          ASTNode* node,
                                          FisicsDim8* outDim,
                                          const FisicsUnitDef** outUnitDef,
                                          bool* outUnitResolved) {
    if (!ctx || !node || !outDim) return false;
    if (outUnitDef) *outUnitDef = NULL;
    if (outUnitResolved) *outUnitResolved = false;
    const FisicsUnitsExprResult* result = fisics_extension_lookup_units_expr_result(ctx, node);
    if (!result || !result->resolved) return false;
    *outDim = result->dim;
    if (outUnitDef) *outUnitDef = result->unitDef;
    if (outUnitResolved) *outUnitResolved = result->unitResolved;
    return true;
}

static bool record_identifier_result(CompilerContext* ctx, ASTNode* node) {
    if (!ctx || !node || node->type != AST_IDENTIFIER) return false;
    const FisicsUnitsAnnotation* ann = fisics_extension_lookup_units_annotation_binding(ctx, node);
    if (!ann || !ann->resolved || ann->dimDuplicateCount > 1) return false;
    return fisics_extension_set_units_expr_result_with_unit(ctx,
                                                            node,
                                                            ann->dim,
                                                            true,
                                                            ann->unitResolved ? ann->unitDef : NULL,
                                                            ann->unitResolved);
}

static bool is_units_preserving_unary_op(const char* op) {
    if (!op) return false;
    return strcmp(op, "+") == 0 ||
           strcmp(op, "-") == 0 ||
           strcmp(op, "++") == 0 ||
           strcmp(op, "--") == 0;
}

static void maybe_record_unary_result(CompilerContext* ctx, ASTNode* node) {
    if (!ctx || !node || node->type != AST_UNARY_EXPRESSION) return;
    if (!is_units_preserving_unary_op(node->expr.op)) return;
    FisicsDim8 operandDim = fisics_dim_zero();
    const FisicsUnitDef* operandUnit = NULL;
    bool unitResolved = false;
    if (!lookup_resolved_expr_metadata(ctx, node->expr.left, &operandDim, &operandUnit, &unitResolved)) return;
    (void)fisics_extension_set_units_expr_result_with_unit(ctx,
                                                           node,
                                                           operandDim,
                                                           true,
                                                           operandUnit,
                                                           unitResolved);
}

static void maybe_record_cast_result(CompilerContext* ctx, ASTNode* node) {
    if (!ctx || !node || node->type != AST_CAST_EXPRESSION) return;
    FisicsDim8 dim = fisics_dim_zero();
    const FisicsUnitDef* unit = NULL;
    bool unitResolved = false;
    if (!lookup_resolved_expr_metadata(ctx, node->castExpr.expression, &dim, &unit, &unitResolved)) return;
    (void)fisics_extension_set_units_expr_result_with_unit(ctx, node, dim, true, unit, unitResolved);
}

static void maybe_record_comma_result(CompilerContext* ctx, ASTNode* node) {
    if (!ctx || !node || node->type != AST_COMMA_EXPRESSION || node->commaExpr.exprCount == 0) return;
    ASTNode* tail = node->commaExpr.expressions
                        ? node->commaExpr.expressions[node->commaExpr.exprCount - 1]
                        : NULL;
    FisicsDim8 dim = fisics_dim_zero();
    const FisicsUnitDef* unit = NULL;
    bool unitResolved = false;
    if (!lookup_resolved_expr_metadata(ctx, tail, &dim, &unit, &unitResolved)) return;
    (void)fisics_extension_set_units_expr_result_with_unit(ctx, node, dim, true, unit, unitResolved);
}

static bool is_units_add_sub_op(const char* op) {
    return op && (strcmp(op, "+") == 0 || strcmp(op, "-") == 0);
}

static bool is_units_mul_div_op(const char* op) {
    return op && (strcmp(op, "*") == 0 || strcmp(op, "/") == 0);
}

static bool is_units_comparison_op(const char* op) {
    if (!op) return false;
    return strcmp(op, "==") == 0 ||
           strcmp(op, "!=") == 0 ||
           strcmp(op, "<") == 0 ||
           strcmp(op, "<=") == 0 ||
           strcmp(op, ">") == 0 ||
           strcmp(op, ">=") == 0;
}

static const char* compound_assignment_base_op(const char* op) {
    if (!op) return NULL;
    if (strcmp(op, "+=") == 0) return "+";
    if (strcmp(op, "-=") == 0) return "-";
    if (strcmp(op, "*=") == 0) return "*";
    if (strcmp(op, "/=") == 0) return "/";
    return NULL;
}

static bool units_resolved_and_different(const FisicsUnitDef* leftUnit,
                                         bool leftUnitResolved,
                                         const FisicsUnitDef* rightUnit,
                                         bool rightUnitResolved) {
    return leftUnitResolved && rightUnitResolved && leftUnit && rightUnit && leftUnit != rightUnit;
}

static void collect_function_return_units(ASTNode* node,
                                          CompilerContext* ctx,
                                          bool* found,
                                          bool* conflict,
                                          FisicsDim8* dim,
                                          const FisicsUnitDef** unit,
                                          bool* unitResolved) {
    if (!node || !ctx || !found || !conflict || !dim || !unit || !unitResolved || *conflict) return;

    switch (node->type) {
        case AST_BLOCK:
        case AST_PROGRAM:
            for (size_t i = 0; i < node->block.statementCount; ++i) {
                collect_function_return_units(node->block.statements ? node->block.statements[i] : NULL,
                                              ctx,
                                              found,
                                              conflict,
                                              dim,
                                              unit,
                                              unitResolved);
            }
            break;

        case AST_RETURN: {
            FisicsDim8 returnDim = fisics_dim_zero();
            const FisicsUnitDef* returnUnit = NULL;
            bool returnUnitResolved = false;
            if (!lookup_resolved_expr_metadata(ctx,
                                               node->returnStmt.returnValue,
                                               &returnDim,
                                               &returnUnit,
                                               &returnUnitResolved)) {
                break;
            }
            if (!*found) {
                *found = true;
                *dim = returnDim;
                *unit = returnUnit;
                *unitResolved = returnUnitResolved;
                break;
            }
            if (!fisics_dim_equal(*dim, returnDim) ||
                *unitResolved != returnUnitResolved ||
                (*unitResolved && returnUnitResolved && *unit != returnUnit)) {
                *conflict = true;
            }
            break;
        }

        case AST_IF_STATEMENT:
            collect_function_return_units(node->ifStmt.thenBranch, ctx, found, conflict, dim, unit, unitResolved);
            collect_function_return_units(node->ifStmt.elseBranch, ctx, found, conflict, dim, unit, unitResolved);
            break;

        case AST_FOR_LOOP:
            collect_function_return_units(node->forLoop.body, ctx, found, conflict, dim, unit, unitResolved);
            break;

        case AST_WHILE_LOOP:
            collect_function_return_units(node->whileLoop.body, ctx, found, conflict, dim, unit, unitResolved);
            break;

        case AST_SWITCH:
            for (size_t i = 0; i < node->switchStmt.caseListSize; ++i) {
                collect_function_return_units(node->switchStmt.caseList ? node->switchStmt.caseList[i] : NULL,
                                              ctx,
                                              found,
                                              conflict,
                                              dim,
                                              unit,
                                              unitResolved);
            }
            break;

        case AST_CASE:
            for (size_t i = 0; i < node->caseStmt.caseBodySize; ++i) {
                collect_function_return_units(node->caseStmt.caseBody ? node->caseStmt.caseBody[i] : NULL,
                                              ctx,
                                              found,
                                              conflict,
                                              dim,
                                              unit,
                                              unitResolved);
            }
            break;

        case AST_LABEL_DECLARATION:
            collect_function_return_units(node->label.statement, ctx, found, conflict, dim, unit, unitResolved);
            break;

        case AST_STATEMENT_EXPRESSION:
            collect_function_return_units(node->statementExpr.block, ctx, found, conflict, dim, unit, unitResolved);
            break;

        case AST_CONDITIONAL_DIRECTIVE:
            collect_function_return_units(node->conditionalDirective.body, ctx, found, conflict, dim, unit, unitResolved);
            break;

        default:
            break;
    }
}

static void maybe_record_function_call_result(CompilerContext* ctx, ASTNode* node) {
    if (!ctx || !node || node->type != AST_FUNCTION_CALL || node_is_explicit_units_convert_call(node)) return;
    const FisicsUnitsCallArgContract* contract = fisics_extension_lookup_units_call_arg_contract(
        ctx,node,FISICS_UNITS_RETURN_CONTRACT_INDEX);
    if (contract && contract->resolved) {
        fisics_extension_set_units_expr_result_with_unit(ctx,node,contract->dim,true,
            contract->unitDef,contract->unitResolved);
        return;
    }
    ASTNode* definition = fisics_extension_lookup_units_function_binding(ctx,node->functionCall.callee);
    if (!definition || definition->type != AST_FUNCTION_DEFINITION) return;

    bool found = false;
    bool conflict = false;
    FisicsDim8 returnDim = fisics_dim_zero();
    const FisicsUnitDef* returnUnit = NULL;
    bool returnUnitResolved = false;
    collect_function_return_units(definition->functionDef.body,
                                  ctx,
                                  &found,
                                  &conflict,
                                  &returnDim,
                                  &returnUnit,
                                  &returnUnitResolved);
    if (!found || conflict) return;

    (void)fisics_extension_set_units_expr_result_with_unit(ctx,
                                                           node,
                                                           returnDim,
                                                           true,
                                                           returnUnitResolved ? returnUnit : NULL,
                                                           returnUnitResolved);
}

static const char* explicit_conversion_context_for_binary(const char* op) {
    if (!op) return "expression";
    if (strcmp(op, "+") == 0) return "addition";
    if (strcmp(op, "-") == 0) return "subtraction";
    if (strcmp(op, "==") == 0 || strcmp(op, "!=") == 0 ||
        strcmp(op, "<") == 0 || strcmp(op, "<=") == 0 ||
        strcmp(op, ">") == 0 || strcmp(op, ">=") == 0) {
        return "comparison";
    }
    return "expression";
}

static void maybe_report_binary_mismatch(CompilerContext* ctx,
                                         ASTNode* node,
                                         FisicsDim8 leftDim,
                                         FisicsDim8 rightDim) {
    if (!ctx || !node || node->type != AST_BINARY_EXPRESSION) return;
    const char* op = node->expr.op;
    if (!is_units_add_sub_op(op)) return;
    if (fisics_dim_equal(leftDim, rightDim)) return;

    if (strcmp(op, "+") == 0) {
        fisics_extension_diag_units_add_dim_mismatch(ctx, node, leftDim, rightDim);
    } else {
        fisics_extension_diag_units_sub_dim_mismatch(ctx, node, leftDim, rightDim);
    }
}

static void maybe_record_binary_result(CompilerContext* ctx, ASTNode* node) {
    if (!ctx || !node || node->type != AST_BINARY_EXPRESSION) return;
    FisicsDim8 leftDim = fisics_dim_zero();
    FisicsDim8 rightDim = fisics_dim_zero();
    const FisicsUnitDef* leftUnit = NULL;
    const FisicsUnitDef* rightUnit = NULL;
    bool leftUnitResolved = false;
    bool rightUnitResolved = false;
    if (!lookup_resolved_expr_metadata(ctx, node->expr.left, &leftDim, &leftUnit, &leftUnitResolved) ||
        !lookup_resolved_expr_metadata(ctx, node->expr.right, &rightDim, &rightUnit, &rightUnitResolved)) {
        return;
    }

    const char* op = node->expr.op;
    if (is_units_add_sub_op(op)) {
        if (!fisics_dim_equal(leftDim, rightDim)) {
            maybe_report_binary_mismatch(ctx, node, leftDim, rightDim);
            return;
        }
        if (units_resolved_and_different(leftUnit, leftUnitResolved, rightUnit, rightUnitResolved)) {
            fisics_extension_diag_units_implicit_unit_conversion(ctx,
                                                                 node,
                                                                 explicit_conversion_context_for_binary(op),
                                                                 rightUnit,
                                                                 leftUnit);
            return;
        }
        (void)fisics_extension_set_units_expr_result_with_unit(ctx,
                                                               node,
                                                               leftDim,
                                                               true,
                                                               leftUnitResolved ? leftUnit : NULL,
                                                               leftUnitResolved && leftUnit == rightUnit);
        return;
    }

    if (is_units_mul_div_op(op)) {
        FisicsDim8 outDim = fisics_dim_zero();
        bool ok = (strcmp(op, "*") == 0)
                      ? fisics_dim_add(leftDim, rightDim, &outDim)
                      : fisics_dim_sub(leftDim, rightDim, &outDim);
        if (!ok) {
            fisics_extension_diag_units_exponent_overflow(ctx, node, op, leftDim, rightDim);
            return;
        }
        const FisicsUnitDef* outUnit = NULL;
        bool outUnitResolved = false;
        bool leftDimensionless = fisics_dim_is_dimensionless(leftDim);
        bool rightDimensionless = fisics_dim_is_dimensionless(rightDim);
        if (strcmp(op, "*") == 0) {
            if (leftDimensionless && rightUnitResolved) {
                outUnit = rightUnit;
                outUnitResolved = true;
            } else if (rightDimensionless && leftUnitResolved) {
                outUnit = leftUnit;
                outUnitResolved = true;
            }
        } else {
            if (rightDimensionless && leftUnitResolved) {
                outUnit = leftUnit;
                outUnitResolved = true;
            }
        }
        (void)fisics_extension_set_units_expr_result_with_unit(ctx, node, outDim, true, outUnit, outUnitResolved);
        return;
    }

    if (is_units_comparison_op(op)) {
        if (!fisics_dim_equal(leftDim, rightDim)) {
            fisics_extension_diag_units_compare_dim_mismatch(ctx, node, leftDim, rightDim);
            return;
        }
        if (units_resolved_and_different(leftUnit, leftUnitResolved, rightUnit, rightUnitResolved)) {
            fisics_extension_diag_units_implicit_unit_conversion(ctx,
                                                                 node,
                                                                 explicit_conversion_context_for_binary(op),
                                                                 rightUnit,
                                                                 leftUnit);
            return;
        }
        (void)fisics_extension_set_units_expr_result(ctx, node, fisics_dim_zero(), true);
    }
}

static bool units_annotation_is_concrete(const FisicsUnitsAnnotation* ann) {
    return ann && ann->resolved && ann->dimDuplicateCount <= 1 && ann->unitResolved && ann->unitDef;
}

static bool units_annotations_same_concrete(const FisicsUnitsAnnotation* a,
                                            const FisicsUnitsAnnotation* b) {
    return units_annotation_is_concrete(a) &&
           units_annotation_is_concrete(b) &&
           fisics_dim_equal(a->dim, b->dim) &&
           a->unitDef == b->unitDef;
}

static UnitsPointerAlias* find_units_pointer_alias(CompilerContext* ctx, const ASTNode* declaration) {
    UnitsExprWalk* walk = ctx->unitsExprWalk;
    if (!declaration) return NULL;
    for (size_t i = walk->aliasCount; i > 0; --i) {
        if (walk->aliases[i - 1].declaration == declaration)
            return &walk->aliases[i - 1];
    }
    return NULL;
}

static const ParsedType* lookup_bound_units_parsed_type(CompilerContext* ctx, ASTNode* node) {
    if (!ctx || !node) return NULL;
    return fisics_extension_lookup_units_symbol_type_binding(ctx, node);
}

static const FisicsUnitsAnnotation* lookup_assignment_lvalue_units_annotation(CompilerContext* ctx,
                                                                              ASTNode* node,
                                                                              int depth);

static const FisicsUnitsAnnotation* lookup_address_target_units_annotation(CompilerContext* ctx,
                                                                          ASTNode* node,
                                                                          int depth) {
    if (!ctx || !node || depth > 16) return NULL;

    if (node->type == AST_UNARY_EXPRESSION && node->expr.op && strcmp(node->expr.op, "&") == 0) {
        return lookup_assignment_lvalue_units_annotation(ctx, node->expr.left, depth + 1);
    }

    if (node->type == AST_TERNARY_EXPRESSION) {
        const FisicsUnitsAnnotation* left =
            lookup_address_target_units_annotation(ctx, node->ternaryExpr.trueExpr, depth + 1);
        const FisicsUnitsAnnotation* right =
            lookup_address_target_units_annotation(ctx, node->ternaryExpr.falseExpr, depth + 1);
        return units_annotations_same_concrete(left, right) ? left : NULL;
    }

    if (node->type == AST_COMMA_EXPRESSION && node->commaExpr.exprCount > 0) {
        ASTNode* tail = node->commaExpr.expressions
                            ? node->commaExpr.expressions[node->commaExpr.exprCount - 1]
                            : NULL;
        return lookup_address_target_units_annotation(ctx, tail, depth + 1);
    }

    if (node->type == AST_CAST_EXPRESSION) {
        return lookup_address_target_units_annotation(ctx, node->castExpr.expression, depth + 1);
    }

    if (node->type == AST_IDENTIFIER) {
        UnitsPointerAlias* alias = find_units_pointer_alias(ctx, fisics_units_lookup_origin(ctx, node));
        return alias ? alias->annotation : NULL;
    }

    return NULL;
}

/* Follow only C operations that select storage within a homogeneous array.
 * Pointer variables use the current flow fact, never their original initializer. */
static const FisicsUnitsAnnotation* row_origin(CompilerContext* ctx, ASTNode* node, unsigned depth) {
    if (!node || depth > 32) return NULL;
    const FisicsUnitsAnnotation* ann = NULL;
    switch (node->type) {
        case AST_IDENTIFIER: {
            UnitsPointerAlias* alias = find_units_pointer_alias(ctx, fisics_units_lookup_origin(ctx, node));
            if (alias) return alias->rowOriginKnown ? alias->annotation : NULL;
            ann = fisics_extension_lookup_units_annotation_binding(ctx, node);
            break;
        }
        case AST_DOT_ACCESS: {
            if (node->memberAccess.base->type != AST_IDENTIFIER) return NULL;
            const ParsedType* base = lookup_bound_units_parsed_type(ctx, node->memberAccess.base);
            if (!base) return NULL;
            TypeInfo info = typeInfoFromParsedType(base, ctx->unitsExprWalk->rootScope);
            if (info.category != TYPEINFO_STRUCT) return NULL;
            ASTNode* def = resolve_units_record_definition(base, &info, ctx);
            ASTNode* field = NULL;
            const ParsedType* slot = NULL;
            if (!lookup_units_record_field(def, node->memberAccess.field, 0, &field, &slot)) return NULL;
            for (size_t i = 0; i < field->varDecl.varCount; ++i)
                if (astVarDeclTypeAt(field, i) == slot) {
                    ann = fisics_extension_lookup_units_declarator_annotation(ctx, field, i);
                    break;
                }
            break;
        }
        case AST_ARRAY_ACCESS:
            /* C semantic analysis has already normalized the pointer operand. */
            return row_origin(ctx, node->arrayAccess.array, depth + 1);
        case AST_POINTER_DEREFERENCE:
            return row_origin(ctx, node->pointerDeref.pointer, depth + 1);
        case AST_UNARY_EXPRESSION:
            if (node->expr.op && (!strcmp(node->expr.op, "&") || !strcmp(node->expr.op, "*")))
                return row_origin(ctx, node->expr.left, depth + 1);
            return NULL;
        case AST_BINARY_EXPRESSION:
            if (node->expr.pointerOperand == 1) return row_origin(ctx, node->expr.left, depth + 1);
            if (node->expr.pointerOperand == 2) return row_origin(ctx, node->expr.right, depth + 1);
            return NULL;
        default:
            return NULL;
    }
    if (!ann || !ann->resolved || ann->dimDuplicateCount > 1) return NULL;
    const ParsedType* original = astVarDeclTypeAt(ann->node, ann->declaratorIndex);
    if (!original || original->kind != TYPE_PRIMITIVE || !parsedTypeIsDirectArray(original) ||
        original->pointerDepth || original->isComplex || original->isImaginary) return NULL;
    for (size_t i = 0; i < original->derivationCount; ++i)
        if (original->derivations[i].kind != TYPE_DERIVATION_ARRAY) return NULL;
    return ann;
}

// Read inference starts at a named scalar and follows plain pointer copies.
static bool known_scalar_read_source(CompilerContext* ctx, ASTNode* value,
                                     const FisicsUnitsAnnotation* ann) {
    if (!ann || !value) return false;
    if (value->type == AST_IDENTIFIER) {
        UnitsPointerAlias* source = find_units_pointer_alias(ctx, fisics_units_lookup_origin(ctx, value));
        return source && source->scalarReadKnown;
    }
    return value->type == AST_UNARY_EXPRESSION && value->expr.op && !strcmp(value->expr.op, "&") &&
           value->expr.left && value->expr.left->type == AST_IDENTIFIER;
}

static void maybe_remember_units_pointer_alias(CompilerContext* ctx,
                                               ASTNode* nameNode,
                                               const ParsedType* type,
                                               DesignatedInit* init) {
    UnitsExprWalk* walk = ctx->unitsExprWalk;
    if (!nameNode || !type || type->isExtern) return;
    TypeInfo info = typeInfoFromParsedType(type, walk->rootScope);
    if (info.category != TYPEINFO_POINTER || info.isVolatile) return;
    bool addressTaken;
    bool mayChange = fisics_units_pointer_may_change(ctx, nameNode, &addressTaken);
    if (!walk->currentFunction || type->isStatic) {
        // Static-duration initialization runs once. Only immutable storage or an
        // unmodified private pointer can re-use that fact on every function entry.
        if (!init || (!info.isConst && (!type->isStatic || mayChange))) return;
    }
    if (walk->aliasCount == walk->aliasCapacity) {
        size_t capacity = walk->aliasCapacity ? 2 * walk->aliasCapacity : 8;
        UnitsPointerAlias* grown = realloc(walk->aliases, capacity * sizeof(*grown));
        if (!grown) return;
        walk->aliases = grown;
        walk->aliasCapacity = capacity;
    }
    const FisicsUnitsAnnotation* ann =
        lookup_address_target_units_annotation(ctx, init ? init->expression : NULL, 0);
    bool erasesType = typeInfoIsVoidPointer(&info);
    const FisicsUnitsAnnotation* row = erasesType ? NULL : row_origin(ctx, init ? init->expression : NULL, 0);
    UnitsPointerAlias alias = {
        .declaration = nameNode, .mayChange = mayChange, .addressTaken = addressTaken,
        .annotation = row ? row : ann, .rowOriginKnown = row != NULL, .erasesPointeeType = erasesType,
        .scalarReadKnown = known_scalar_read_source(ctx, init ? init->expression : NULL, ann)
    };
    walk->aliases[walk->aliasCount++] = alias;
}

static void forget_mutable_alias_targets(CompilerContext* ctx) {
    UnitsExprWalk* walk = ctx->unitsExprWalk;
    for (size_t i = 0; i < walk->aliasCount; ++i)
        if (walk->aliases[i].mayChange) walk->aliases[i].annotation = NULL;
}

// A subsequent iteration can see an address captured later in the loop body.
static void enter_possible_backedge(CompilerContext* ctx) {
    forget_mutable_alias_targets(ctx);
    for (size_t i = 0; i < ctx->unitsExprWalk->aliasCount; ++i) {
        UnitsPointerAlias* alias = &ctx->unitsExprWalk->aliases[i];
        alias->mayHaveEscapedOnBackedge |= alias->addressTaken;
    }
}

// A direct assignment still establishes a target up to the next indirect effect.
static void invalidate_indirectly_writable_targets(CompilerContext* ctx, ASTNode* target) {
    UnitsExprWalk* walk = ctx->unitsExprWalk;
    const ParsedType* type = target ? lookup_bound_units_parsed_type(ctx, target) : NULL;
    if (type) {
        // These scalar writes cannot alter a live pointer object's representation.
        TypeInfo info = typeInfoFromParsedType(type, walk->rootScope);
        if (info.category == TYPEINFO_FLOAT ||
            (info.category == TYPEINFO_INTEGER && info.primitive != TOKEN_CHAR)) return;
    }
    for (size_t i = 0; i < walk->aliasCount; ++i)
        if (walk->aliases[i].mayHaveEscapedOnBackedge)
            walk->aliases[i].annotation = NULL;
}

// A return arm cannot supply a pointer target to the next statement.
static bool ends_in_return(const ASTNode* stmt) {
    if (!stmt) return false;
    if (stmt->type == AST_RETURN) return true;
    if (stmt->type == AST_BLOCK && stmt->block.statements && stmt->block.statementCount)
        return ends_in_return(stmt->block.statements[stmt->block.statementCount - 1]);
    if (stmt->type == AST_IF_STATEMENT)
        return ends_in_return(stmt->ifStmt.thenBranch) && ends_in_return(stmt->ifStmt.elseBranch);
    return false;
}

// Each arm starts with the same incoming facts. Only agreement survives the join.
static void walk_alias_branches(CompilerContext* ctx, ASTNode* left, ASTNode* right, bool unevaluated) {
    UnitsExprWalk* walk = ctx->unitsExprWalk;
    size_t count = walk->aliasCount;
    UnitsPointerAlias* saved = count ? malloc(count * sizeof(*saved)) : NULL;
    if (count && !saved) {
        forget_mutable_alias_targets(ctx);
        walk_expr_results(left, ctx);
        forget_mutable_alias_targets(ctx);
        walk_expr_results(right, ctx);
        forget_mutable_alias_targets(ctx);
        return;
    }
    if (count) memcpy(saved, walk->aliases, count * sizeof(*saved));
    walk_expr_results(left, ctx);
    walk->aliasCount = count;
    if (unevaluated) {
        if (count) memcpy(walk->aliases, saved, count * sizeof(*saved));
        free(saved);
        return;
    }
    for (size_t i = 0; i < count; ++i) {
        UnitsPointerAlias result = walk->aliases[i];
        walk->aliases[i] = saved[i];
        saved[i] = result;
    }
    walk_expr_results(right, ctx);
    walk->aliasCount = count;
    bool rightReturns = ends_in_return(right);
    if (rightReturns || ends_in_return(left)) {
        if (count && rightReturns) memcpy(walk->aliases, saved, count * sizeof(*saved));
        free(saved);
        return;
    }
    for (size_t i = 0; i < count; ++i) {
        UnitsPointerAlias* alias = &walk->aliases[i];
        alias->rowOriginKnown &= saved[i].rowOriginKnown && alias->annotation == saved[i].annotation;
        alias->scalarReadKnown &= saved[i].scalarReadKnown && saved[i].annotation == alias->annotation;
        alias->escaped |= saved[i].escaped;
        alias->mayHaveEscapedOnBackedge |= saved[i].mayHaveEscapedOnBackedge;
        if (alias->escaped || (!alias->rowOriginKnown && !units_annotations_same_concrete(saved[i].annotation, alias->annotation)))
            alias->annotation = NULL;
    }
    free(saved);
}

static bool lookup_member_base_type_info(CompilerContext* ctx,
                                         ASTNode* base,
                                         bool pointerAccess,
                                         TypeInfo* outInfo) {
    if (!ctx || !base || !outInfo || !ctx->unitsExprWalk->rootScope) return false;
    const ParsedType* parsed = lookup_bound_units_parsed_type(ctx, base);
    ParsedType scratch;
    memset(&scratch, 0, sizeof(scratch));
    bool haveScratch = false;

    if (base->type == AST_POINTER_DEREFERENCE) {
        const ParsedType* ptrParsed = lookup_bound_units_parsed_type(ctx, base->pointerDeref.pointer);
        if (ptrParsed) {
            scratch = parsedTypePointerTargetType(ptrParsed);
            parsed = &scratch;
            haveScratch = true;
        }
    }

    if (!parsed) return false;
    if (pointerAccess) {
        ParsedType target = parsedTypePointerTargetType(parsed);
        if (haveScratch) {
            parsedTypeFree(&scratch);
            haveScratch = false;
        }
        scratch = target;
        parsed = &scratch;
        haveScratch = true;
    }

    *outInfo = typeInfoFromParsedType(parsed, ctx->unitsExprWalk->rootScope);
    if (haveScratch) {
        parsedTypeFree(&scratch);
    }
    return outInfo->category != TYPEINFO_INVALID;
}

static const FisicsUnitsAnnotation* lookup_member_units_annotation(CompilerContext* ctx,
                                                                  ASTNode* node,
                                                                  int depth) {
    if (!ctx || !node || depth > 16) return NULL;
    if (node->type != AST_DOT_ACCESS && node->type != AST_POINTER_ACCESS) return NULL;
    if (!node->memberAccess.field || !node->memberAccess.field[0]) return NULL;
    if (lookup_bound_units_parsed_type(ctx, node)) return NULL;

    TypeInfo baseInfo = makeInvalidType();
    if (!lookup_member_base_type_info(ctx,
                                      node->memberAccess.base,
                                      node->type == AST_POINTER_ACCESS,
                                      &baseInfo)) {
        return NULL;
    }
    if (!type_info_is_record(&baseInfo)) {
        return NULL;
    }

    ASTNode* recordDef = resolve_units_record_definition(baseInfo.originalType, &baseInfo, ctx);
    if (!recordDef) {
        return NULL;
    }

    ASTNode* fieldDecl = NULL;
    if (!lookup_units_record_field(recordDef, node->memberAccess.field, 0, &fieldDecl, NULL)) {
        return NULL;
    }
    const FisicsUnitsAnnotation* ann = fisics_extension_lookup_units_annotation(ctx, fieldDecl);
    if (units_annotation_is_concrete(ann)) return ann;
    return NULL;
}

static const FisicsUnitsAnnotation* lookup_assignment_lvalue_units_annotation(CompilerContext* ctx,
                                                                              ASTNode* node,
                                                                              int depth) {
    if (!ctx || !node || depth > 16) return NULL;

    const FisicsUnitsAnnotation* ann = fisics_extension_lookup_units_annotation_binding(ctx, node);
    if (units_annotation_is_concrete(ann)) return ann;

    switch (node->type) {
        case AST_ARRAY_ACCESS: {
            ann = lookup_assignment_lvalue_units_annotation(ctx, node->arrayAccess.array, depth + 1);
            if (ann) return ann;
            long long index;
            if (node->arrayAccess.index && node->arrayAccess.index->type == AST_NUMBER_LITERAL &&
                constEvalInteger(node->arrayAccess.index, ctx->unitsExprWalk->rootScope, &index, false) && index == 0)
                return lookup_address_target_units_annotation(ctx, node->arrayAccess.array, depth + 1);
            return NULL;
        }
        case AST_DOT_ACCESS:
        case AST_POINTER_ACCESS:
            return lookup_member_units_annotation(ctx, node, depth + 1);
        case AST_POINTER_DEREFERENCE:
            return lookup_address_target_units_annotation(ctx, node->pointerDeref.pointer, depth + 1);
        case AST_UNARY_EXPRESSION:
            if (node->expr.op && strcmp(node->expr.op, "*") == 0) {
                return lookup_address_target_units_annotation(ctx, node->expr.left, depth + 1);
            }
            break;
        case AST_COMMA_EXPRESSION:
            if (node->commaExpr.exprCount > 0) {
                ASTNode* tail = node->commaExpr.expressions
                                    ? node->commaExpr.expressions[node->commaExpr.exprCount - 1]
                                    : NULL;
                return lookup_assignment_lvalue_units_annotation(ctx, tail, depth + 1);
            }
            break;
        case AST_CAST_EXPRESSION:
            return lookup_assignment_lvalue_units_annotation(ctx, node->castExpr.expression, depth + 1);
        default:
            break;
    }

    return NULL;
}

static bool fill_units_from_lvalue_annotation(CompilerContext* ctx,
                                              ASTNode* target,
                                              FisicsDim8* outDim,
                                              const FisicsUnitDef** outUnit,
                                              bool* outUnitResolved) {
    if (!ctx || !target || !outDim || !outUnit || !outUnitResolved) return false;
    const FisicsUnitsAnnotation* ann = lookup_assignment_lvalue_units_annotation(ctx, target, 0);
    if (!units_annotation_is_concrete(ann)) return false;
    *outDim = ann->dim;
    *outUnit = ann->unitDef;
    *outUnitResolved = true;
    return true;
}

/* Recover a unit for a direct scalar store only when every incoming path
 * agrees and the pointer object's address has never been taken. */
static const FisicsUnitsAnnotation* joined_store_target(CompilerContext* ctx, ASTNode* store) {
    UnitsExprWalk* walk = ctx->unitsExprWalk;
    ASTNode* lhs = store->assignment.target;
    if (!lhs || !walk->currentFunction) return NULL;
    ASTNode* pointer = NULL;
    if (lhs->type == AST_ARRAY_ACCESS) {
        long long index;
        if (!lhs->arrayAccess.index || lhs->arrayAccess.index->type != AST_NUMBER_LITERAL ||
            !constEvalInteger(lhs->arrayAccess.index,walk->rootScope,&index,false) || index != 0) return NULL;
        pointer = lhs->arrayAccess.array;
    } else if (lhs->type == AST_POINTER_DEREFERENCE) pointer = lhs->pointerDeref.pointer;
    else if (lhs->type == AST_UNARY_EXPRESSION && lhs->expr.op && !strcmp(lhs->expr.op,"*"))
        pointer = lhs->expr.left;
    if (!pointer || pointer->type != AST_IDENTIFIER) return NULL;
    UnitsPointerAlias* alias = find_units_pointer_alias(ctx, fisics_units_lookup_origin(ctx,pointer));
    if (!alias || !alias->mayChange || alias->escaped || alias->addressTaken) return NULL;
    const FisicsUnitsAnnotation* ann = fisics_units_store_flow(ctx,walk->rootScope,
        walk->currentFunction->functionDef.body,store,alias->declaration);
    if (!units_annotation_is_concrete(ann)) return NULL;
    const ParsedType* original = astVarDeclTypeAt(ann->node,ann->declaratorIndex);
    const ParsedType* access = lookup_bound_units_parsed_type(ctx,lhs);
    if (!access || !original) return NULL;
    TypeInfo a = typeInfoFromParsedType(original,walk->rootScope);
    TypeInfo b = typeInfoFromParsedType(access,walk->rootScope);
    return (a.category == TYPEINFO_INTEGER || a.category == TYPEINFO_FLOAT) &&
           a.category == b.category && a.primitive == b.primitive && a.bitWidth == b.bitWidth &&
           a.isSigned == b.isSigned && a.isComplex == b.isComplex && a.isImaginary == b.isImaginary ? ann : NULL;
}

static void maybe_record_assignment_result(CompilerContext* ctx, ASTNode* node) {
    if (!ctx || !node || node->type != AST_ASSIGNMENT) return;
    if (!node->assignment.op) return;
    FisicsDim8 targetDim = fisics_dim_zero();
    FisicsDim8 valueDim = fisics_dim_zero();
    const FisicsUnitDef* targetUnit = NULL;
    const FisicsUnitDef* valueUnit = NULL;
    bool targetUnitResolved = false;
    bool valueUnitResolved = false;
    bool haveTarget = lookup_resolved_expr_metadata(ctx,
                                                    node->assignment.target,
                                                    &targetDim,
                                                    &targetUnit,
                                                    &targetUnitResolved);
    if (!haveTarget) {
        haveTarget = fill_units_from_lvalue_annotation(ctx,
                                                       node->assignment.target,
                                                       &targetDim,
                                                       &targetUnit,
                                                       &targetUnitResolved);
    }
    if (!haveTarget) {
        const FisicsUnitsAnnotation* joined = joined_store_target(ctx,node);
        if (joined) {
            haveTarget = targetUnitResolved = true;
            targetDim = joined->dim;
            targetUnit = joined->unitDef;
        }
    }
    if (!haveTarget ||
        !lookup_resolved_expr_metadata(ctx, node->assignment.value, &valueDim, &valueUnit, &valueUnitResolved)) {
        return;
    }

    if (strcmp(node->assignment.op, "=") == 0) {
        /* Authored literal writes adopt the lvalue representation, just like
         * declaration initializers. Never relabel identifiers or call results. */
        if (fisics_units_is_literal_value(node->assignment.value)) {
            (void)fisics_extension_set_units_expr_result_with_unit(ctx, node,
                targetDim, true, targetUnit, targetUnitResolved);
            return;
        }
        if (!fisics_dim_equal(targetDim, valueDim)) {
            fisics_extension_diag_units_assign_dim_mismatch(ctx, node, targetDim, valueDim);
            return;
        }
        if (units_resolved_and_different(targetUnit, targetUnitResolved, valueUnit, valueUnitResolved)) {
            fisics_extension_diag_units_implicit_unit_conversion(ctx,
                                                                 node->assignment.value ? node->assignment.value : node,
                                                                 "assignment",
                                                                 valueUnit,
                                                                 targetUnit);
            return;
        }
        (void)fisics_extension_set_units_expr_result_with_unit(ctx,
                                                               node,
                                                               targetDim,
                                                               true,
                                                               targetUnitResolved ? targetUnit : NULL,
                                                               targetUnitResolved);
        return;
    }

    const char* baseOp = compound_assignment_base_op(node->assignment.op);
    if (!baseOp) return;

    if (strcmp(baseOp, "+") == 0 || strcmp(baseOp, "-") == 0) {
        if (!fisics_dim_equal(targetDim, valueDim)) {
            if (strcmp(baseOp, "+") == 0) {
                fisics_extension_diag_units_add_dim_mismatch(ctx, node, targetDim, valueDim);
            } else {
                fisics_extension_diag_units_sub_dim_mismatch(ctx, node, targetDim, valueDim);
            }
            return;
        }
        if (units_resolved_and_different(targetUnit, targetUnitResolved, valueUnit, valueUnitResolved)) {
            fisics_extension_diag_units_implicit_unit_conversion(ctx,
                                                                 node,
                                                                 "compound assignment",
                                                                 valueUnit,
                                                                 targetUnit);
            return;
        }
        (void)fisics_extension_set_units_expr_result_with_unit(ctx,
                                                               node,
                                                               targetDim,
                                                               true,
                                                               targetUnitResolved ? targetUnit : NULL,
                                                               targetUnitResolved);
        return;
    }

    FisicsDim8 combinedDim = fisics_dim_zero();
    bool ok = (strcmp(baseOp, "*") == 0)
                  ? fisics_dim_add(targetDim, valueDim, &combinedDim)
                  : fisics_dim_sub(targetDim, valueDim, &combinedDim);
    if (!ok) {
        fisics_extension_diag_units_exponent_overflow(ctx, node, baseOp, targetDim, valueDim);
        return;
    }
    if (!fisics_dim_equal(targetDim, combinedDim)) {
        fisics_extension_diag_units_assign_dim_mismatch(ctx, node, targetDim, combinedDim);
        return;
    }
    (void)fisics_extension_set_units_expr_result_with_unit(ctx,
                                                           node,
                                                           targetDim,
                                                           true,
                                                           targetUnitResolved ? targetUnit : NULL,
                                                           targetUnitResolved);
}

static void maybe_record_ternary_result(CompilerContext* ctx, ASTNode* node) {
    if (!ctx || !node || node->type != AST_TERNARY_EXPRESSION) return;
    FisicsDim8 trueDim = fisics_dim_zero();
    FisicsDim8 falseDim = fisics_dim_zero();
    const FisicsUnitDef* trueUnit = NULL;
    const FisicsUnitDef* falseUnit = NULL;
    bool trueUnitResolved = false;
    bool falseUnitResolved = false;
    if (!lookup_resolved_expr_metadata(ctx, node->ternaryExpr.trueExpr, &trueDim, &trueUnit, &trueUnitResolved) ||
        !lookup_resolved_expr_metadata(ctx, node->ternaryExpr.falseExpr, &falseDim, &falseUnit, &falseUnitResolved)) {
        return;
    }
    if (!fisics_dim_equal(trueDim, falseDim)) {
        fisics_extension_diag_units_ternary_dim_mismatch(ctx, node, trueDim, falseDim);
        return;
    }
    if (units_resolved_and_different(trueUnit, trueUnitResolved, falseUnit, falseUnitResolved)) {
        fisics_extension_diag_units_implicit_unit_conversion(ctx,
                                                             node,
                                                             "ternary result",
                                                             falseUnit,
                                                             trueUnit);
        return;
    }
    (void)fisics_extension_set_units_expr_result_with_unit(ctx,
                                                           node,
                                                           trueDim,
                                                           true,
                                                           trueUnitResolved ? trueUnit : NULL,
                                                           trueUnitResolved && trueUnit == falseUnit);
}

static const char* string_literal_payload(const ASTNode* node) {
    if (!node || node->type != AST_STRING_LITERAL) return NULL;
    const char* payload = NULL;
    (void)ast_literal_encoding(node->valueNode.value, &payload);
    return payload;
}

static bool lookup_conversion_target_unit(ASTNode* targetNode,
                                          const FisicsUnitDef** outUnit,
                                          const char** outText) {
    if (outUnit) *outUnit = NULL;
    if (outText) *outText = NULL;
    const char* payload = string_literal_payload(targetNode);
    if (!payload || payload[0] == '\0') return false;
    if (outText) *outText = payload;
    return outUnit ? fisics_unit_lookup(payload, outUnit) : true;
}

static bool node_is_explicit_units_convert_call(const ASTNode* node) {
    if (!node || node->type != AST_FUNCTION_CALL || !node->functionCall.callee) return false;
    if (node->functionCall.callee->type != AST_IDENTIFIER) return false;
    const char* name = node->functionCall.callee->valueNode.value;
    return name &&
           (strcmp(name, "fisics_convert_unit") == 0 ||
            strcmp(name, "__builtin_fisics_convert_unit") == 0);
}

static void maybe_record_units_conversion_call(CompilerContext* ctx, ASTNode* node) {
    if (!ctx || !node_is_explicit_units_convert_call(node) || node->functionCall.argumentCount != 2) return;
    ASTNode* sourceNode = node->functionCall.arguments ? node->functionCall.arguments[0] : NULL;
    ASTNode* targetNode = node->functionCall.arguments ? node->functionCall.arguments[1] : NULL;
    FisicsDim8 sourceDim = fisics_dim_zero();
    const FisicsUnitDef* sourceUnit = NULL;
    bool sourceUnitResolved = false;
    if (!lookup_resolved_expr_metadata(ctx, sourceNode, &sourceDim, &sourceUnit, &sourceUnitResolved)) {
        return;
    }

    const FisicsUnitDef* targetUnit = NULL;
    const char* targetText = NULL;
    if (!lookup_conversion_target_unit(targetNode, &targetUnit, &targetText) || !targetUnit) {
        fisics_extension_diag_units_conversion_invalid_target(ctx,
                                                              node,
                                                              targetText ? targetText : "",
                                                              "explicit conversion target must name a seeded concrete unit string");
        return;
    }
    if (!sourceUnitResolved || !sourceUnit) {
        fisics_extension_diag_units_conversion_requires_source_unit(ctx, node, targetText ? targetText : targetUnit->name);
        return;
    }

    const char* detail = NULL;
    if (!fisics_unit_can_convert(sourceUnit, targetUnit, &detail)) {
        fisics_extension_diag_units_conversion_incompatible(ctx, node, sourceUnit, targetUnit, detail);
        return;
    }
    (void)fisics_extension_set_units_expr_result_with_unit(ctx,
                                                           node,
                                                           targetUnit->dim,
                                                           true,
                                                           targetUnit,
                                                           true);
}

static bool type_info_is_record(const TypeInfo* info) {
    return info && (info->category == TYPEINFO_STRUCT || info->category == TYPEINFO_UNION);
}

static ASTNode* resolve_units_record_definition(const ParsedType* parsedType,
                                                const TypeInfo* info,
                                                CompilerContext* ctx) {
    if (parsedType && parsedType->inlineStructOrUnionDef) {
        ASTNode* def = parsedType->inlineStructOrUnionDef;
        if (def->type == AST_STRUCT_DEFINITION || def->type == AST_UNION_DEFINITION) {
            return def;
        }
    }
    if (!info || !ctx || !info->userTypeName || !type_info_is_record(info)) {
        return NULL;
    }
    CCTagKind kind = (info->category == TYPEINFO_UNION) ? CC_TAG_UNION : CC_TAG_STRUCT;
    ASTNode* def = cc_tag_definition(ctx, kind, info->userTypeName);
    if (!def || (def->type != AST_STRUCT_DEFINITION && def->type != AST_UNION_DEFINITION)) {
        return NULL;
    }
    return def;
}

static bool lookup_units_record_field(ASTNode* recordDef,
                                      const char* fieldName,
                                      size_t positionalIndex,
                                      ASTNode** outFieldDecl,
                                      const ParsedType** outFieldType) {
    if (outFieldDecl) *outFieldDecl = NULL;
    if (outFieldType) *outFieldType = NULL;
    if (!recordDef || (recordDef->type != AST_STRUCT_DEFINITION &&
                       recordDef->type != AST_UNION_DEFINITION)) {
        return false;
    }

    size_t ordinal = 0;
    for (size_t i = 0; i < recordDef->structDef.fieldCount; ++i) {
        ASTNode* field = recordDef->structDef.fields ? recordDef->structDef.fields[i] : NULL;
        if (!field || field->type != AST_VARIABLE_DECLARATION) {
            continue;
        }
        for (size_t k = 0; k < field->varDecl.varCount; ++k) {
            ASTNode* name = field->varDecl.varNames ? field->varDecl.varNames[k] : NULL;
            const char* nameValue = (name && name->type == AST_IDENTIFIER) ? name->valueNode.value : NULL;
            bool matched = false;
            if (fieldName && fieldName[0]) {
                matched = nameValue && strcmp(nameValue, fieldName) == 0;
            } else {
                matched = ordinal == positionalIndex;
            }
            if (matched) {
                if (outFieldDecl) *outFieldDecl = field;
                if (outFieldType) {
                    *outFieldType = field->varDecl.declaredTypes ? &field->varDecl.declaredTypes[k]
                                                                  : &field->varDecl.declaredType;
                }
                return true;
            }
            ++ordinal;
        }
    }
    return false;
}

static void validate_units_aggregate_initializer(CompilerContext* ctx,
                                                 const ParsedType* aggregateType,
                                                 ASTNode* compoundExpr,
                                                 int depth) {
    if (!ctx || !aggregateType || !compoundExpr || compoundExpr->type != AST_COMPOUND_LITERAL) return;
    UnitsExprWalk* walk = ctx->unitsExprWalk;
    if (!walk->rootScope || depth > 16) return;

    TypeInfo aggregateInfo = typeInfoFromParsedType(aggregateType, walk->rootScope);
    if (!type_info_is_record(&aggregateInfo)) return;

    ASTNode* recordDef = resolve_units_record_definition(aggregateType, &aggregateInfo, ctx);
    if (!recordDef) return;

    size_t positionalIndex = 0;
    for (size_t i = 0; i < compoundExpr->compoundLiteral.entryCount; ++i) {
        DesignatedInit* entry =
            compoundExpr->compoundLiteral.entries ? compoundExpr->compoundLiteral.entries[i] : NULL;
        if (!entry || !entry->expression) {
            if (entry && (!entry->fieldName || !entry->fieldName[0])) {
                ++positionalIndex;
            }
            continue;
        }

        ASTNode* fieldDecl = NULL;
        const ParsedType* fieldType = NULL;
        if (!lookup_units_record_field(recordDef,
                                       entry->fieldName,
                                       positionalIndex,
                                       &fieldDecl,
                                       &fieldType)) {
            if (!entry->fieldName || !entry->fieldName[0]) {
                ++positionalIndex;
            }
            continue;
        }

        if (entry->expression->type == AST_COMPOUND_LITERAL && fieldType) {
            TypeInfo fieldInfo = typeInfoFromParsedType(fieldType, walk->rootScope);
            if (type_info_is_record(&fieldInfo)) {
                validate_units_aggregate_initializer(ctx, fieldType, entry->expression, depth + 1);
            } else {
                fisics_units_validate_initializer(ctx, fieldDecl, entry->expression, false);
            }
        } else {
            fisics_units_validate_initializer(ctx, fieldDecl, entry->expression, false);
        }

        if (!entry->fieldName || !entry->fieldName[0]) {
            ++positionalIndex;
        }
    }
}

static void record_scalar_access(CompilerContext* ctx, ASTNode* access, ASTNode* pointer) {
    UnitsExprWalk* walk = ctx->unitsExprWalk;
    fisics_units_record_access_result(ctx, access);
    if (fisics_extension_lookup_units_expr_result(ctx, access)) return;
    const ParsedType* element = lookup_bound_units_parsed_type(ctx, access);
    const FisicsUnitsAnnotation* row = row_origin(ctx, access, 0);
    if (row && element) {
        const ParsedType* original = astVarDeclTypeAt(row->node, row->declaratorIndex);
        TypeInfo loaded = typeInfoFromParsedType(element, walk->rootScope);
        if ((loaded.category == TYPEINFO_FLOAT || loaded.category == TYPEINFO_INTEGER) &&
            loaded.primitive == original->primitiveType && !loaded.isComplex && !loaded.isImaginary) {
            fisics_extension_note_units_annotation_binding(ctx, access, row);
            fisics_extension_set_units_expr_result_with_unit(ctx, access, row->dim, true,
                                                              row->unitDef, row->unitResolved);
            return;
        }
    }
    if (!pointer || pointer->type != AST_IDENTIFIER ||
        fisics_extension_lookup_units_expr_result(ctx, access)) return;
    UnitsPointerAlias* alias = find_units_pointer_alias(ctx, fisics_units_lookup_origin(ctx, pointer));
    if (!alias || !alias->scalarReadKnown || !alias->annotation) return;
    if (access->type == AST_ARRAY_ACCESS) {
        ASTNode* index = access->arrayAccess.index;
        long long offset;
        if (!index || index->type != AST_NUMBER_LITERAL ||
            !constEvalInteger(index, walk->rootScope, &offset, false) || offset != 0) return;
    }
    const FisicsUnitsAnnotation* ann = alias->annotation;
    const ParsedType* original = astVarDeclTypeAt(ann->node, ann->declaratorIndex);
    const ParsedType* loaded = lookup_bound_units_parsed_type(ctx, access);
    if (!loaded || !original) return;
    TypeInfo from = typeInfoFromParsedType(original, walk->rootScope);
    TypeInfo to = typeInfoFromParsedType(loaded, walk->rootScope);
    if ((from.category != TYPEINFO_INTEGER && from.category != TYPEINFO_FLOAT) ||
        to.category != from.category || to.primitive != from.primitive || to.bitWidth != from.bitWidth ||
        to.isSigned != from.isSigned || to.isComplex != from.isComplex || to.isImaginary != from.isImaginary)
        return;
    fisics_extension_set_units_expr_result_with_unit(ctx, access, ann->dim, true, ann->unitDef, true);
}

static void walk_designated_init(ASTNode* declNode, size_t declaratorIndex, DesignatedInit* init, CompilerContext* ctx) {
    if (!init) return;
    walk_expr_results(init->indexExpr, ctx);
    walk_expr_results(init->expression, ctx);
    fisics_units_validate_declarator_initializer(ctx, declNode, declaratorIndex, init->expression);
}

static void walk_expr_results(ASTNode* node, CompilerContext* ctx) {
    UnitsExprWalk* walk = ctx->unitsExprWalk;
    if (!node) return;

    switch (node->type) {
        case AST_PROGRAM:
        case AST_BLOCK: {
            size_t count = walk->aliasCount;
            for (size_t i = 0; i < node->block.statementCount; ++i) {
                walk_expr_results(node->block.statements ? node->block.statements[i] : NULL, ctx);
            }
            walk->aliasCount = count;
            break;
        }

        case AST_STATEMENT_EXPRESSION:
            walk_expr_results(node->statementExpr.block, ctx);
            break;

        case AST_VARIABLE_DECLARATION:
            for (size_t i = 0; i < node->varDecl.varCount; ++i) {
                DesignatedInit* init = node->varDecl.initializers ? node->varDecl.initializers[i] : NULL;
                walk_designated_init(node, i, init, ctx);
                maybe_remember_units_pointer_alias(ctx,
                                                   node->varDecl.varNames ? node->varDecl.varNames[i] : NULL,
                                                   astVarDeclTypeAt(node, i), init);
                if (init && init->expression && init->expression->type == AST_COMPOUND_LITERAL) {
                    const ParsedType* varType = astVarDeclTypeAt(node, i);
                    if (varType && init->expression->compoundLiteral.literalType.kind == TYPE_INVALID) {
                        validate_units_aggregate_initializer(ctx, varType, init->expression, 0);
                    }
                }
            }
            walk_expr_results(node->varDecl.arraySize, ctx);
            walk_expr_results(node->varDecl.bitFieldWidth, ctx);
            break;

        case AST_STRUCT_DEFINITION:
        case AST_UNION_DEFINITION:
            for (size_t i = 0; i < node->structDef.fieldCount; ++i) {
                walk_expr_results(node->structDef.fields ? node->structDef.fields[i] : NULL, ctx);
            }
            break;

        case AST_ENUM_DEFINITION:
            for (size_t i = 0; i < node->enumDef.memberCount; ++i) {
                walk_expr_results(node->enumDef.values ? node->enumDef.values[i] : NULL, ctx);
            }
            break;

        case AST_CONDITIONAL_DIRECTIVE:
            walk_expr_results(node->conditionalDirective.body, ctx);
            break;

        case AST_FUNCTION_DECLARATION:
            for (size_t i = 0; i < node->functionDecl.paramCount; ++i) {
                walk_expr_results(node->functionDecl.parameters ? node->functionDecl.parameters[i] : NULL, ctx);
            }
            break;

        case AST_FUNCTION_DEFINITION: {
            size_t count = walk->aliasCount;
            ASTNode* previous = walk->currentFunction;
            walk->currentFunction = node;
            for (size_t i = 0; i < node->functionDef.paramCount; ++i) {
                walk_expr_results(node->functionDef.parameters ? node->functionDef.parameters[i] : NULL, ctx);
            }
            walk_expr_results(node->functionDef.body, ctx);
            walk->aliasCount = count;
            walk->currentFunction = previous;
            break;
        }

        case AST_IF_STATEMENT:
            walk_expr_results(node->ifStmt.condition, ctx);
            walk_alias_branches(ctx, node->ifStmt.thenBranch, node->ifStmt.elseBranch, false);
            break;

        case AST_FOR_LOOP: {
            size_t count = walk->aliasCount;
            walk_expr_results(node->forLoop.initializer, ctx);
            enter_possible_backedge(ctx);
            walk_expr_results(node->forLoop.condition, ctx);
            walk_expr_results(node->forLoop.body, ctx);
            forget_mutable_alias_targets(ctx);
            walk_expr_results(node->forLoop.increment, ctx);
            forget_mutable_alias_targets(ctx);
            walk->aliasCount = count;
            break;
        }

        case AST_WHILE_LOOP:
            enter_possible_backedge(ctx);
            walk_expr_results(node->whileLoop.condition, ctx);
            walk_expr_results(node->whileLoop.body, ctx);
            forget_mutable_alias_targets(ctx);
            break;

        case AST_SWITCH:
            walk_expr_results(node->switchStmt.condition, ctx);
            for (size_t i = 0; i < node->switchStmt.caseListSize; ++i) {
                walk_expr_results(node->switchStmt.caseList ? node->switchStmt.caseList[i] : NULL, ctx);
            }
            forget_mutable_alias_targets(ctx);
            break;

        case AST_CASE:
            forget_mutable_alias_targets(ctx);
            walk_expr_results(node->caseStmt.caseValue, ctx);
            for (size_t i = 0; i < node->caseStmt.caseBodySize; ++i) {
                walk_expr_results(node->caseStmt.caseBody ? node->caseStmt.caseBody[i] : NULL, ctx);
            }
            break;

        case AST_RETURN:
            walk_expr_results(node->returnStmt.returnValue, ctx);
            fisics_units_validate_return(ctx,walk->currentFunction,node);
            break;

        case AST_LABEL_DECLARATION:
            enter_possible_backedge(ctx);
            walk_expr_results(node->label.statement, ctx);
            break;

        case AST_SEQUENCE:
            walk_expr_results(node->expr.left, ctx);
            walk_expr_results(node->expr.right, ctx);
            break;

        case AST_TERNARY_EXPRESSION:
            walk_expr_results(node->ternaryExpr.condition, ctx);
            walk_alias_branches(ctx, node->ternaryExpr.trueExpr, node->ternaryExpr.falseExpr, false);
            maybe_record_ternary_result(ctx, node);
            break;

        case AST_BINARY_EXPRESSION:
            walk_expr_results(node->expr.left, ctx);
            if (node->expr.op && (!strcmp(node->expr.op, "&&") || !strcmp(node->expr.op, "||")))
                walk_alias_branches(ctx, node->expr.right, NULL, false);
            else
                walk_expr_results(node->expr.right, ctx);
            maybe_record_binary_result(ctx, node);
            break;

        case AST_SIZEOF:
        case AST_ALIGNOF:
            walk_alias_branches(ctx, node->expr.left, NULL, true);
            maybe_record_unary_result(ctx, node);
            break;

        case AST_UNARY_EXPRESSION:
            walk_expr_results(node->expr.left, ctx);
            walk_expr_results(node->expr.right, ctx);
            maybe_record_unary_result(ctx, node);
            if (node->expr.op && node->expr.left && node->expr.left->type == AST_IDENTIFIER) {
                UnitsPointerAlias* alias = find_units_pointer_alias(ctx, fisics_units_lookup_origin(ctx, node->expr.left));
                if (alias && !strcmp(node->expr.op, "&")) alias->escaped = true;
                if (alias && (alias->escaped || !strcmp(node->expr.op, "++") || !strcmp(node->expr.op, "--")))
                    alias->annotation = NULL;
            }
            if (node->expr.left && node->expr.left->type != AST_IDENTIFIER && node->expr.op &&
                (!strcmp(node->expr.op, "++") || !strcmp(node->expr.op, "--")))
                invalidate_indirectly_writable_targets(ctx, node->expr.left);
            if (node->expr.op && strcmp(node->expr.op, "*") == 0)
                record_scalar_access(ctx, node, node->expr.left);
            break;

        case AST_ASSIGNMENT:
            walk_expr_results(node->assignment.target, ctx);
            walk_expr_results(node->assignment.value, ctx);
            maybe_record_assignment_result(ctx, node);
            if (node->assignment.target && node->assignment.target->type == AST_IDENTIFIER) {
                UnitsPointerAlias* alias = find_units_pointer_alias(ctx,
                    fisics_units_lookup_origin(ctx, node->assignment.target));
                if (alias) {
                    ASTNode* value = !alias->escaped && node->assignment.op && !strcmp(node->assignment.op, "=")
                        ? node->assignment.value : NULL;
                    const FisicsUnitsAnnotation* row = alias->erasesPointeeType ? NULL : row_origin(ctx, value, 0);
                    alias->rowOriginKnown = row != NULL;
                    alias->annotation = row ? row : lookup_address_target_units_annotation(ctx, value, 0);
                    alias->scalarReadKnown = known_scalar_read_source(ctx, node->assignment.value, alias->annotation);
                }
            } else {
                invalidate_indirectly_writable_targets(ctx, node->assignment.target);
            }
            break;

        case AST_COMMA_EXPRESSION:
            for (size_t i = 0; i < node->commaExpr.exprCount; ++i) {
                walk_expr_results(node->commaExpr.expressions ? node->commaExpr.expressions[i] : NULL, ctx);
            }
            maybe_record_comma_result(ctx, node);
            break;

        case AST_CAST_EXPRESSION:
            walk_expr_results(node->castExpr.expression, ctx);
            maybe_record_cast_result(ctx, node);
            break;

        case AST_ARRAY_ACCESS:
            walk_expr_results(node->arrayAccess.array, ctx);
            walk_expr_results(node->arrayAccess.index, ctx);
            record_scalar_access(ctx, node, node->arrayAccess.array);
            break;

        case AST_POINTER_DEREFERENCE:
            walk_expr_results(node->pointerDeref.pointer, ctx);
            record_scalar_access(ctx, node, node->pointerDeref.pointer);
            break;

        case AST_POINTER_ACCESS:
        case AST_DOT_ACCESS:
            walk_expr_results(node->memberAccess.base, ctx);
            fisics_units_record_access_result(ctx, node);
            break;

        case AST_STRUCT_FIELD_ACCESS:
            walk_expr_results(node->structFieldAccess.structInstance, ctx);
            break;

        case AST_FUNCTION_CALL:
            walk_expr_results(node->functionCall.callee, ctx);
            for (size_t i = 0; i < node->functionCall.argumentCount; ++i) {
                walk_expr_results(node->functionCall.arguments ? node->functionCall.arguments[i] : NULL, ctx);
            }
            maybe_record_units_conversion_call(ctx, node);
            if (!fisics_units_record_math_result(ctx, node))
                maybe_record_function_call_result(ctx, node);
            fisics_units_validate_call_arguments(ctx, node, walk->rootScope);
            invalidate_indirectly_writable_targets(ctx, NULL);
            break;

        case AST_COMPOUND_LITERAL:
            for (size_t i = 0; i < node->compoundLiteral.entryCount; ++i) {
                walk_designated_init(node, 0,
                                     node->compoundLiteral.entries ? node->compoundLiteral.entries[i] : NULL,
                                     ctx);
            }
            if (node->compoundLiteral.literalType.kind != TYPE_INVALID) {
                validate_units_aggregate_initializer(ctx, &node->compoundLiteral.literalType, node, 0);
            }
            break;

        case AST_NUMBER_LITERAL:
        case AST_CHAR_LITERAL:
            record_dimensionless_literal(ctx, node);
            break;

        case AST_IDENTIFIER:
            (void)record_identifier_result(ctx, node);
            break;

        default:
            break;
    }
}

void fisics_units_run_expr_semantics(ASTNode* root, Scope* globalScope) {
    if (!root || !globalScope || !globalScope->ctx) return;
    CompilerContext* ctx = globalScope->ctx;
    UnitsExprWalk walk = {.rootScope = globalScope};
    ctx->unitsExprWalk = &walk;

    fisics_extension_clear_units_expr_results(ctx);
    walk_expr_results(root, ctx);
    ctx->unitsExprWalk = NULL;
    free(walk.aliases);
}
