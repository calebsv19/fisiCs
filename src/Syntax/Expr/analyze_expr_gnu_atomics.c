// SPDX-License-Identifier: Apache-2.0
#include "analyze_expr_internal.h"
#include "const_eval.h"
#include "syntax_errors.h"
#include "Parser/Helpers/parsed_type.h"
#include <string.h>

static ParsedType atomicPointee(const TypeInfo* info, Scope* scope) {
    ParsedType pointer = parsedTypeClone(info ? info->originalType : NULL);
    (void)parsedTypeResolvePlainNamedTypedefInScope(&pointer, scope);
    ParsedType target = parsedTypePointerTargetType(&pointer);
    parsedTypeFree(&pointer);
    (void)parsedTypeResolvePlainNamedTypedefInScope(&target, scope);
    return target;
}

static bool orderValue(ASTNode* node, Scope* scope, const TypeInfo* args,
                       size_t index, bool load, long long* value) {
    *value = -1; /* runtime order: backend conservatively uses seq_cst */
    if (!typeInfoIsInteger(&args[index])) {
        reportNodeError(node, "Atomic memory order must have integer type", NULL);
        return false;
    }
    long long constant;
    if (!constEvalInteger(node->functionCall.arguments[index], scope, &constant, true))
        return true;
    if (constant < 0 || constant > 5 || (load && (constant == 3 || constant == 4))) {
        reportNodeError(node, "Invalid atomic memory order", NULL);
        return false;
    }
    *value = constant;
    return true;
}

bool analyzeGnuAtomicCall(ASTNode* node, Scope* scope, const char* name,
                          const TypeInfo* args, TypeInfo* result) {
    bool load = name && strcmp(name, "__atomic_load_n") == 0;
    bool fetch = name && strcmp(name, "__atomic_fetch_add") == 0;
    bool cas = name && strcmp(name, "__atomic_compare_exchange_n") == 0;
    if (!load && !fetch && !cas) return false;
    size_t count = load ? 2 : fetch ? 3 : 6;
    if (node->functionCall.argumentCount != count || !args) {
        reportNodeError(node, "Wrong number of arguments to GNU atomic builtin", name);
        return true;
    }
    ParsedType target = atomicPointee(&args[0], scope);
    TypeInfo value = typeInfoFromParsedType(&target, scope);
    bool supported = typeInfoIsPointerLike(&args[0]) && typeInfoIsInteger(&value) &&
                     (value.bitWidth == 8 || value.bitWidth == 16 ||
                      value.bitWidth == 32 || value.bitWidth == 64) &&
                     target.primitiveType != TOKEN_BOOL;
    if (!supported || (!load && target.isConst)) {
        reportNodeError(node, "GNU atomic builtin requires a pointer to a supported integer object", name);
        parsedTypeFree(&target);
        return true;
    }
    *result = cas ? makeIntegerType(1, false, TOKEN_BOOL)
                  : makeIntegerType(value.bitWidth, value.isSigned, value.primitive);
    if (!load && !typeInfoIsInteger(&args[cas ? 2 : 1]))
        reportNodeError(node, "Atomic desired value must have integer type", name);
    if (cas) {
        ParsedType expected = atomicPointee(&args[1], scope);
        TypeInfo expectedInfo = typeInfoFromParsedType(&expected, scope);
        if (!typeInfoIsPointerLike(&args[1]) || expected.isConst || expected.isVolatile ||
            !typeInfoIsInteger(&expectedInfo) || expectedInfo.bitWidth != value.bitWidth ||
            expectedInfo.isSigned != value.isSigned)
            reportNodeError(node, "Atomic expected pointer must reference matching writable integer storage", name);
        parsedTypeFree(&expected);
        if (!typeInfoIsInteger(&args[3]))
            reportNodeError(node, "Atomic weak flag must have integer type", name);
    }
    long long success = -1, failure = -1;
    bool valid = orderValue(node, scope, args, load ? 1 : fetch ? 2 : 4, load, &success);
    if (cas && orderValue(node, scope, args, 5, true, &failure) && valid &&
        success >= 0 && failure >= 0) {
        bool allowed = failure == 0 ||
                       (failure == 1 && (success == 1 || success == 2 || success == 4 || success == 5)) ||
                       (failure == 2 && (success == 2 || success == 4 || success == 5)) ||
                       (failure == 5 && success == 5);
        if (!allowed) reportNodeError(node, "Atomic failure order is stronger than success order", name);
    }
    parsedTypeFree(&target);
    return true;
}
