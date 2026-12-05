// SPDX-License-Identifier: Apache-2.0
#include "analyze_decls_internal.h"
#include "Syntax/target_layout.h"
#include <limits.h>

static void enumError(ASTNode* member, const char* message) {
    addErrorWithRanges(member->location, member->macroCallSite, member->macroDefinition,
                       message, member->valueNode.value);
}

static ParsedType enumIntegerType(unsigned bits, bool isUnsigned) {
    ParsedType type = makeEnumValueParsedType();
    type.primitiveType = bits > 32 ? TOKEN_LONG : TOKEN_INT;
    type.isUnsigned = isUnsigned;
    return type;
}

void analyzeEnumMembers(ASTNode* node, Scope* scope) {
    const TargetLayout* layout = cc_get_target_layout(scope->ctx);
    bool gnu = cc_has_compat_feature(scope->ctx, CC_COMPAT_PROFILE_GNU);
    /* The extension uses target int/long carriers, never a host-sized guess. */
    bool supportedTarget = layout && layout->intBits == 32 && layout->longBits == 64;
    ConstEvalResult current = {0};
    bool haveCurrent = false, haveNegative = false;
    long long minimum = 0;
    unsigned long long maximum = 0;
    node->enumDef.representationBits = 32;
    node->enumDef.unsignedIntRepresentation = false;
    for (size_t i = 0; i < node->enumDef.memberCount; ++i) {
        ASTNode* member = node->enumDef.members[i];
        if (!member || member->type != AST_IDENTIFIER) continue;
        ASTNode* expr = node->enumDef.values ? node->enumDef.values[i] : NULL;
        ConstEvalResult value = { .isConst=true, .bitWidth=32 };
        if (expr) {
            if (enumExprHasOverflowingIntegerLiteral(expr, scope))
                enumError(member, "Enumerator value contains an out-of-range integer literal");
            value = constEvalIntegerResult(expr, scope, true);
            if (!value.isConst) enumError(member, "Enumerator value is not a constant expression");
        } else if (haveCurrent) {
            value = current;
            if ((current.isUnsigned && (unsigned long long)current.value == ULLONG_MAX) ||
                (!current.isUnsigned && current.value == LLONG_MAX)) {
                enumError(member, "Implicit enumerator value exceeds the supported integer range");
                value.isConst = false;
            } else if (current.isUnsigned) {
                value.value = (long long)((unsigned long long)current.value + 1ULL);
            } else value.value = current.value + 1;
        }
        bool fitsInt = value.isConst && !(value.isUnsigned && value.value < 0) &&
                       enumValueFitsIntRange(value.value, scope);
        if (value.isConst && !fitsInt && !(gnu && supportedTarget))
            enumError(member, "Enumerator value is out of range for type 'int'");
        if (value.isConst) {
            if (!value.isUnsigned && value.value < 0) {
                haveNegative = true;
                if (value.value < minimum) minimum = value.value;
            } else if ((unsigned long long)value.value > maximum)
                maximum = (unsigned long long)value.value;
            current = value;
            haveCurrent = true;
        }
        ParsedType type = enumIntegerType(32, false);
        if (gnu && supportedTarget && !fitsInt) {
            bool u = value.isUnsigned && value.value < 0;
            unsigned bits = 64;
            if (value.value >= 0 && (unsigned long long)value.value <= UINT32_MAX) {
                bits = 32; u = true;
            } else if (value.value >= 0) u = value.isUnsigned;
            type = enumIntegerType(bits, u);
        }
        Symbol* sym = calloc(1, sizeof(*sym));
        if (!sym) continue;
        resetFunctionSignature(sym);
        sym->name = strdup(member->valueNode.value);
        sym->kind = SYMBOL_ENUM;
        sym->type = type;
        sym->definition = node;
        sym->hasConstValue = value.isConst;
        sym->constValue = value.value;
        sym->storage = STORAGE_NONE;
        sym->linkage = LINKAGE_NONE;
        if (!addToScope(scope, sym)) enumError(member, "Redefinition of enum constant");
        member->valueNode.hasEnumValue = value.isConst;
        member->valueNode.enumValue = value.value;
        member->valueNode.enumType = type;
    }
    if (!gnu || !supportedTarget) return;
    if (haveNegative && maximum > LLONG_MAX) {
        addErrorWithRanges(node->location, node->macroCallSite, node->macroDefinition,
            "Enum range has no supported integer representation", NULL);
        return;
    }
    unsigned bits = haveNegative
        ? ((minimum < INT32_MIN || maximum > INT32_MAX) ? 64 : 32)
        : (maximum > UINT32_MAX ? 64 : 32);
    node->enumDef.representationBits = bits;
    node->enumDef.unsignedIntRepresentation = !haveNegative;
    /* Constants fitting int stay int; wider constants have the compatible
       enum carrier, including mixed negative/positive 64-bit ranges. */
    for (size_t i = 0; i < node->enumDef.memberCount; ++i) {
        ASTNode* member = node->enumDef.members[i];
        if (!member || !member->valueNode.hasEnumValue) continue;
        ParsedType* type = &member->valueNode.enumType;
        if (type->primitiveType == TOKEN_INT && !type->isUnsigned) continue;
        *type = enumIntegerType(bits, !haveNegative);
        Symbol* sym = lookupSymbol(&scope->table, member->valueNode.value);
        if (sym && sym->kind == SYMBOL_ENUM && sym->definition == node) sym->type = *type;
    }
}
