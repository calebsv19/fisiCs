// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "Extensions/Units/units_model.h"
#include "Extensions/Units/units_math_semantics.h"
#include "Extensions/Units/units_registry.h"
#include "Extensions/SemanticMetadata/semantic_metadata_model.h"
#include "Parser/Helpers/parsed_type.h"

struct ASTNode;
struct CompilerContext;
struct DesignatedInit;
struct Scope;
struct Symbol;
struct FisicsPhysicalState;

typedef struct FisicsUnitsAnnotation {
    /* Pipeline-lifetime owner key for the current declaration-side scaffold. */
    struct ASTNode* node;
    size_t declaratorIndex; /* Zero for functions; independent slot for each variable. */
    /* Compiler-owned copies of the source expression and canonical spelling. */
    char* dimExprText;
    char* canonicalText;
    FisicsDim8 dim;
    bool resolved;
    size_t dimDuplicateCount;
    char* unitExprText;
    const FisicsUnitDef* unitDef;
    bool unitResolved;
    size_t unitDuplicateCount;
} FisicsUnitsAnnotation;

typedef struct FisicsUnitsExprResult {
    /*
     * Reserved Phase 3 shape for inferred expression dimensions.
     * Keys are AST nodes and remain valid only for one compile pipeline run.
     */
    struct ASTNode* node;
    FisicsDim8 dim;
    bool resolved;
    const FisicsUnitDef* unitDef;
    bool unitResolved;
} FisicsUnitsExprResult;

typedef struct FisicsUnitsCallArgContract {
    struct ASTNode* callNode;
    size_t argIndex;
    FisicsDim8 dim;
    bool resolved;
    const FisicsUnitDef* unitDef;
    bool unitResolved;
} FisicsUnitsCallArgContract;

typedef struct FisicsUnitsExprBinding {
    struct ASTNode* node;
    const FisicsUnitsAnnotation* annotation;
    ParsedType symbolType;
    bool hasSymbolType;
    bool takesPointerAddress;
    bool mayModifyPointer; /* This identifier use writes or takes the address of pointer storage. */
    struct ASTNode* originNode; /* Actual resolved declaration, including raw storage. */
    struct ASTNode* functionDefinition;
    struct DesignatedInit* initializer;
} FisicsUnitsExprBinding;

typedef struct FisicsExtensionState {
    struct FisicsPhysicalState* physicalState; /* Allocated only for the explicit physical overlay. */
    char** unitsSourceFiles; /* Context-lifetime filenames used by retained AST ranges. */
    size_t unitsSourceFileCount;
    /* Compiler-owned semantic-metadata projection, keyed by resolved symbol. */
    FisicsSemanticMetadataRecord* semanticMetadataRecords;
    size_t semanticMetadataRecordCount;
    size_t semanticMetadataRecordCapacity;
    FisicsSemanticMetadataEdge* semanticMetadataEdges;
    size_t semanticMetadataEdgeCount;
    size_t semanticMetadataEdgeCapacity;

    /*
     * Current Phase 2/2.5 declaration-side storage.
     * One canonical slot per owner node and declarator index, with per-attribute duplicate counters
     * recording repeated [[fisics::dim(...)]] / [[fisics::unit(...)]] use
     * against that same owner in the current scaffold.
     */
    FisicsUnitsAnnotation* unitsAnnotations;
    size_t unitsAnnotationCount;
    size_t unitsAnnotationCapacity;

    /*
     * Reserved expression-result side table for future units algebra.
     * This remains empty in Phase 2.5 and becomes populated in Phase 3+.
     */
    FisicsUnitsExprResult* unitsExprResults;
    size_t unitsExprResultCount;
    size_t unitsExprResultCapacity;

    /*
     * Identifier binding seam for Phase 5 expression inference.
     * Core semantic analysis records the resolved symbol for identifier nodes
     * while lexical scopes are still live so the extension expr pass can infer
     * declaration-owned dimensions without needing its own scope graph.
     */
    FisicsUnitsExprBinding* unitsExprBindings;
    size_t unitsExprBindingCount;
    size_t unitsExprBindingCapacity;

    /* Trusted real math calls identified while lexical symbols are live. */
    FisicsUnitsMathCall* unitsMathCalls;
    size_t unitsMathCallCount;
    size_t unitsMathCallCapacity;

    /*
     * Call-edge parameter contracts captured during core semantic analysis so
     * the units pass can validate indirect callee argument boundaries without
     * reconstructing callable signatures from scratch.
     */
    FisicsUnitsCallArgContract* unitsCallArgContracts;
    size_t unitsCallArgContractCount;
    size_t unitsCallArgContractCapacity;
} FisicsExtensionState;

FisicsExtensionState* fisics_extension_state_create(void);
void fisics_extension_state_destroy(FisicsExtensionState* state);
bool fisics_extension_state_ensure(struct CompilerContext* ctx);

void fisics_extension_note_declaration(struct CompilerContext* ctx, struct ASTNode* node);
void fisics_extension_run_semantic_scaffold(struct ASTNode* root, struct Scope* globalScope);

size_t fisics_extension_units_annotation_count(const struct CompilerContext* ctx);
size_t fisics_extension_units_resolved_count(const struct CompilerContext* ctx);

void fisics_extension_note_units_prefix(struct CompilerContext*,struct ASTNode*,struct ASTAttribute**,size_t);
