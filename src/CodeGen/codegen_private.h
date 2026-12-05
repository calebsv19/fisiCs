// SPDX-License-Identifier: Apache-2.0

#ifndef CODEGEN_PRIVATE_H
#define CODEGEN_PRIVATE_H

#include "codegen_internal.h"

#include "AST/ast_node.h"
#include "Parser/Helpers/designated_init.h"
#include "Parser/Helpers/parsed_type.h"
#include "Syntax/semantic_model.h"
#include "Syntax/target_layout.h"
#include "Utils/profiler.h"

#include <llvm-c/Core.h>
#include <llvm-c/Target.h>

#include <stdbool.h>
#include <stddef.h>

#include "Utils/logging.h"

#ifdef CODEGEN_DEBUG
#define CG_DEBUG(...) LOG_DEBUG("codegen", __VA_ARGS__)
#else
#define CG_DEBUG(...) ((void)0)
#endif

#ifdef CODEGEN_TRACE
#define CG_TRACE(...) LOG_TRACE("codegen", __VA_ARGS__)
#else
#define CG_TRACE(...) ((void)0)
#endif

/* Emit a soft error during codegen; currently routes through logging. */
#define CG_ERROR(...) LOG_ERROR("codegen", __VA_ARGS__)

#ifdef __cplusplus
extern "C" {
#endif

typedef struct NamedValue {
    char* name;
    LLVMValueRef value;
    LLVMTypeRef type;
    LLVMTypeRef elementType;
    LLVMValueRef vlaElementCount;
    const ParsedType* parsedType;
    bool isGlobal;
    bool addressOnly;
} NamedValue;

typedef struct CGTypedefBinding {
    char* name;
    ParsedType parsedType;
} CGTypedefBinding;

typedef struct CGTagBinding {
    char* name;
    const ASTNode* definition;
    bool isUnion;
} CGTagBinding;

typedef struct CGScope {
    NamedValue* entries;
    size_t count;
    size_t capacity;
    CGTypedefBinding* typedefs;
    size_t typedefCount;
    size_t typedefCapacity;
    CGTagBinding* tags;
    size_t tagCount;
    size_t tagCapacity;
    struct CGScope* parent;
} CGScope;

typedef struct LoopTarget {
    LLVMBasicBlockRef breakBB;
    LLVMBasicBlockRef continueBB;
} LoopTarget;

typedef struct NamedType {
    char* name;
    LLVMTypeRef type;
} NamedType;

typedef struct StructFieldInfo {
    char* name;
    /* Declaration-order index in the C aggregate. */
    unsigned index;
    /* Element index in the lowered LLVM struct body. */
    unsigned llvmIndex;
    LLVMTypeRef type;
    ParsedType parsedType;
} StructFieldInfo;

typedef struct StructInfo {
    char* name;
    const ASTNode* definition;
    StructFieldInfo* fields;
    size_t fieldCount;
    bool isUnion;
    LLVMTypeRef llvmType;
} StructInfo;

typedef struct CGLValueInfo {
    bool isBitfield;
    CCTagFieldLayout layout;
    LLVMValueRef storagePtr;
    LLVMTypeRef storageType;
    const ParsedType* fieldParsed;
    bool isFlexBase;
    bool isFlexElement;
    uint64_t flexElemSize;
} CGLValueInfo;

typedef struct CGParamInfo {
    ASTNode* declaration;
    ASTNode* nameNode;
    size_t nameIndex;
    const ParsedType* parsedType;
} CGParamInfo;

typedef struct LabelBinding {
    char* name;
    LLVMBasicBlockRef block;
    bool defined;
} LabelBinding;

typedef struct CGSwitchCaseBinding {
    ASTNode* node;
    LLVMBasicBlockRef block;
} CGSwitchCaseBinding;

typedef struct CGSwitchCaseContext {
    CGSwitchCaseBinding* bindings;
    size_t count;
    struct CGSwitchCaseContext* parent;
} CGSwitchCaseContext;

struct CodegenContext {
    bool hadError; // Sticky failure: never publish a partially lowered module.
    LLVMContextRef llvmContext;
    LLVMModuleRef module;
    LLVMBuilderRef builder;

    CGScope* currentScope;

    LoopTarget* loopStack;
    size_t loopStackSize;
    size_t loopStackCapacity;

    NamedType* namedTypes;
    size_t namedTypeCount;
    size_t namedTypeCapacity;

    StructInfo* structInfos;
    size_t structInfoCount;
    size_t structInfoCapacity;

    LabelBinding* labels;
    size_t labelCount;
    size_t labelCapacity;

    CGSwitchCaseContext* switchCaseContext;

    const SemanticModel* semanticModel;
    CGTypeCache* typeCache;
    const ParsedType* currentFunctionReturnType;
    const char* currentFunctionName;
    bool currentFunctionUsesVariadicSRet;
    LLVMValueRef currentFunctionVariadicSRetPtr;
    LLVMTypeRef currentFunctionVariadicSRetType;
    LLVMValueRef aggregateCallResultDestPtr;
    LLVMTypeRef aggregateCallResultDestType;
    ASTNode* aggregateCallResultDestCall;
    bool verifyFunctions;
};

typedef enum {
    CG_VALUE_UNKNOWN = 0,
    CG_VALUE_BOOL,
    CG_VALUE_SIGNED_INT,
    CG_VALUE_UNSIGNED_INT,
    CG_VALUE_FLOAT,
    CG_VALUE_POINTER,
    CG_VALUE_AGGREGATE
} CGValueCategory;

CGScope* cg_scope_push(CodegenContext* ctx);
void cg_scope_pop(CodegenContext* ctx);
void cg_scope_insert(CGScope* scope,
                     const char* name,
                     LLVMValueRef value,
                     LLVMTypeRef type,
                     bool isGlobal,
                     bool addressOnly,
                     LLVMTypeRef elementType,
                     const ParsedType* parsedType);
NamedValue* cg_scope_lookup(CGScope* scope, const char* name);
void cg_scope_insert_typedef(CGScope* scope, const char* name, const ParsedType* parsedType);
const ParsedType* cg_scope_lookup_typedef(CGScope* scope, const char* name);
void cg_scope_insert_tag(CGScope* scope,
                         const char* name,
                         const ASTNode* definition,
                         bool isUnion);
const ASTNode* cg_scope_lookup_tag(CGScope* scope, const char* name, bool isUnion);

void cg_loop_push(CodegenContext* ctx, LLVMBasicBlockRef breakBB, LLVMBasicBlockRef continueBB);
void cg_loop_pop(CodegenContext* ctx);
LoopTarget cg_loop_peek(const CodegenContext* ctx);
LoopTarget cg_loop_peek_for_continue(const CodegenContext* ctx);

LabelBinding* cg_lookup_label(CodegenContext* ctx, const char* name);
LabelBinding* cg_ensure_label(CodegenContext* ctx, const char* name);
LLVMBasicBlockRef cg_label_ensure_block(CodegenContext* ctx, LabelBinding* binding, LLVMValueRef func);
void cg_clear_labels(CodegenContext* ctx);

LLVMTypeRef cg_get_intptr_type(CodegenContext* ctx);
LLVMValueRef cg_build_entry_alloca(CodegenContext* ctx, LLVMTypeRef type, const char* nameHint);
LLVMValueRef cg_widen_bool_to_int(CodegenContext* ctx, LLVMValueRef value, const char* nameHint);
LLVMValueRef cg_build_pointer_offset(CodegenContext* ctx,
                                     LLVMValueRef basePtr,
                                     LLVMValueRef offsetValue,
                                     const ParsedType* pointerParsed,
                                     LLVMTypeRef elementTypeHint,
                                     const ParsedType* offsetParsed,
                                     bool isSubtract);
LLVMValueRef cg_build_pointer_difference(CodegenContext* ctx,
                                         LLVMValueRef lhsPtr,
                                         LLVMValueRef rhsPtr,
                                         const ParsedType* lhsParsed,
                                         const ParsedType* rhsParsed);
const ParsedType* cg_resolve_expression_type(CodegenContext* ctx, ASTNode* node);
const ParsedType* cg_refine_function_call_result_type(CodegenContext* ctx, ASTNode* callNode);
const ParsedType* cg_resolve_typedef_parsed_type(CodegenContext* ctx, const ParsedType* type);
bool cg_expand_surface_typedef_parsed_type(CodegenContext* ctx, const ParsedType* type, ParsedType* out);
LLVMTypeRef cg_element_type_from_pointer_parsed(CodegenContext* ctx, const ParsedType* parsed);
bool cg_is_volatile_object(const ParsedType* parsed);
LLVMValueRef cg_build_load(CodegenContext* ctx, LLVMTypeRef type, LLVMValueRef ptr, const char* name, const ParsedType* parsed);
LLVMValueRef cg_build_store(CodegenContext* ctx, LLVMValueRef value, LLVMValueRef ptr, const ParsedType* parsed);
bool cg_expression_is_unsigned(CodegenContext* ctx, ASTNode* node);
LLVMIntPredicate cg_select_int_predicate(const char* op, bool preferUnsigned);
bool cg_aggregate_type_contains_union(CodegenContext* ctx,
                                      const ParsedType* parsed,
                                      LLVMTypeRef llvmType);

LLVMValueRef cg_build_truthy(CodegenContext* ctx,
                             LLVMValueRef value,
                             const ParsedType* parsedType,
                             const char* nameHint);
LLVMTypeRef cg_merge_types_for_phi(CodegenContext* ctx,
                                   const ParsedType* a,
                                   const ParsedType* b,
                                   LLVMValueRef aVal,
                                   LLVMValueRef bVal);
LLVMTypeRef cg_lower_parameter_type(CodegenContext* ctx,
                                    const ParsedType* parsed,
                                    bool* outIndirect,
                                    LLVMTypeRef* outValueType);
bool cg_prepare_parameter_type_for_lowering(CodegenContext* ctx,
                                            const ParsedType* parsed,
                                            ParsedType* outAdjusted);
bool cg_size_align_of_parsed(CodegenContext* ctx,
                             const ParsedType* parsed,
                             uint64_t* outSize,
                             uint32_t* outAlign);
// Computes ABI size/align preferring our semantic layout; falls back to LLVM ABI
// if unavailable. When FISICS_DEBUG_LAYOUT is set, logs mismatches between the
// two calculations to help catch layout drift.
bool cg_size_align_for_type(CodegenContext* ctx,
                            const ParsedType* parsed,
                            LLVMTypeRef llvmHint,
                            uint64_t* outSize,
                            uint32_t* outAlign);
LLVMTypeRef cg_element_type_from_pointer(CodegenContext* ctx,
                                         const ParsedType* pointerParsed,
                                         LLVMTypeRef pointerLLVM);
LLVMTypeRef cg_coerce_function_return_type(CodegenContext* ctx, LLVMTypeRef returnType);
LLVMTypeRef cg_external_abi_coerce_param_type(CodegenContext* ctx, LLVMTypeRef paramType);
bool cg_should_lower_indirect_aggregate_return(CodegenContext* ctx, LLVMTypeRef returnType);
bool cg_should_direct_aggregate_result_to_destination(CodegenContext* ctx,
                                                      const ParsedType* parsedType,
                                                      LLVMTypeRef returnType);
bool cg_should_lower_variadic_sret(CodegenContext* ctx,
                                   LLVMTypeRef returnType,
                                   bool isVariadicFunction);
LLVMValueRef cg_pack_aggregate_for_abi_return(CodegenContext* ctx,
                                              LLVMValueRef value,
                                              LLVMTypeRef packedType,
                                              const char* nameHint);
LLVMValueRef cg_unpack_aggregate_from_abi_return(CodegenContext* ctx,
                                                 LLVMValueRef packedValue,
                                                 LLVMTypeRef aggregateType,
                                                 const char* nameHint);
LLVMValueRef cg_cast_value(CodegenContext* ctx,
                           LLVMValueRef value,
                           LLVMTypeRef targetType,
                           const ParsedType* fromParsed,
                           const ParsedType* toParsed,
                           const char* nameHint);
LLVMTypeRef cg_element_type_hint_from_parsed(CodegenContext* ctx, const ParsedType* parsedType);

bool cg_store_initializer_expression(CodegenContext* ctx,
                                     LLVMValueRef destPtr,
                                     LLVMTypeRef destType,
                                     const ParsedType* destParsed,
                                     ASTNode* expr);
bool cg_store_designated_entries(CodegenContext* ctx,
                                 LLVMValueRef destPtr,
                                 LLVMTypeRef destType,
                                 const ParsedType* destParsed,
                                 DesignatedInit** entries,
                                 size_t entryCount);
bool cg_store_compound_literal_into_ptr(CodegenContext* ctx,
                                        LLVMValueRef destPtr,
                                        LLVMTypeRef destType,
                                        const ParsedType* destParsed,
                                        ASTNode* literalNode);
size_t cg_expand_parameters(ASTNode** params,
                            size_t paramCount,
                            CGParamInfo** outInfos,
                            bool* outIsVoidList);
void cg_free_param_infos(CGParamInfo* infos);
LLVMTypeRef* collectParamTypes(CodegenContext* ctx,
                               size_t paramCount,
                               ASTNode** params,
                               size_t* outFlatCount);
bool codegenLValue(CodegenContext* ctx,
                   ASTNode* target,
                   LLVMValueRef* outPtr,
                   LLVMTypeRef* outType,
                   const ParsedType** outParsedType,
                   struct CGLValueInfo* outInfo);
LLVMValueRef buildStructFieldPointer(CodegenContext* ctx,
                                     LLVMValueRef basePtr,
                                     LLVMTypeRef aggregateTypeHint,
                                     const char* structName,
                                     const char* fieldName,
                                     const ParsedType* structParsedHint,
                                     LLVMTypeRef* outFieldType,
                                     const ParsedType** outFieldParsedType);
LLVMValueRef buildArrayElementPointer(CodegenContext* ctx,
                                      LLVMValueRef arrayPtr,
                                      LLVMValueRef index,
                                      const ParsedType* baseParsedHint,
                                      LLVMTypeRef aggregateTypeHint,
                                      LLVMTypeRef elementTypeHint,
                                      LLVMTypeRef* outElementType);
const CCTagFieldLayout* cg_lookup_field_layout(CodegenContext* ctx,
                                               const ParsedType* aggregateParsed,
                                               const char* fieldName);
LLVMTypeRef ensureStructLLVMTypeByName(CodegenContext* ctx, const char* name, bool isUnionHint);
void declareStructSymbol(CodegenContext* ctx, const Symbol* sym);

LLVMValueRef ensureFunction(CodegenContext* ctx,
                            const char* name,
                            const ParsedType* returnType,
                            size_t paramCount,
                            LLVMTypeRef* paramTypes,
                            bool isVariadic,
                            const Symbol* symHint);
void declareFunctionPrototype(CodegenContext* ctx, ASTNode* node);
void declareGlobalVariable(CodegenContext* ctx, ASTNode* node);
void predeclareGlobals(CodegenContext* ctx, ASTNode* program);
void declareGlobalVariableSymbol(CodegenContext* ctx, const Symbol* sym);
void declareFunctionSymbol(CodegenContext* ctx, const Symbol* sym);
void declareFunctionFromParsedType(CodegenContext* ctx,
                                   const char* name,
                                   const ParsedType* functionType,
                                   const ParsedType* declarationType);

LLVMValueRef codegenNode(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenProgram(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenBlock(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenBinaryExpression(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenUnaryExpression(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenTernaryExpression(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenCommaExpression(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenAssignment(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenVariableDeclaration(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenArrayAccess(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenPointerAccess(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenDotAccess(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenPointerDereference(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenIfStatement(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenWhileLoop(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenForLoop(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenLogicalAndOr(CodegenContext* ctx, LLVMValueRef lhsValue, ASTNode* rhsNode, bool isAnd);
LLVMValueRef codegenFunctionDefinition(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenFunctionCall(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenTypedef(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenEnumDefinition(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenCastExpression(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenCompoundLiteral(CodegenContext* ctx, ASTNode* node);
LLVMValueRef cg_emit_compound_literal_pointer(CodegenContext* ctx, ASTNode* node, LLVMTypeRef* outType);
LLVMValueRef codegenReturn(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenBreak(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenContinue(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenNumberLiteral(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenCharLiteral(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenStringLiteral(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenIdentifier(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenSizeof(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenAlignof(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenStatementExpression(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenSwitch(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenCase(CodegenContext* ctx, ASTNode* node);
LLVMTypeRef codegenStructDefinition(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenStructFieldAccess(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenHeapAllocation(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenLabel(CodegenContext* ctx, ASTNode* node);
LLVMValueRef codegenGoto(CodegenContext* ctx, ASTNode* node);

LLVMValueRef cg_build_const_initializer(CodegenContext* ctx,
                                        ASTNode* expr,
                                        LLVMTypeRef targetType,
                                        const ParsedType* parsedType);

#ifdef __cplusplus
}
#endif

#endif /* CODEGEN_PRIVATE_H */

bool cg_aarch64_hfa(CodegenContext *, LLVMTypeRef);
LLVMTypeRef cg_aarch64_hfa_abi_type(CodegenContext *, LLVMTypeRef);
