// SPDX-License-Identifier: Apache-2.0

#include "Parser/Helpers/parsed_type.h"
#include "Parser/parser.h"
#include "Parser/Helpers/parser_helpers.h"
#include "Compiler/compiler_context.h"
#include "Parser/Helpers/parser_attributes.h"
#include "Parser/parser_decl.h"
#include "Parser/Expr/parser_expr.h"
#include "AST/ast_node.h"
#include "Utils/profiler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ParsedType parsedTypeDefault(void) {
    ParsedType t;
    memset(&t, 0, sizeof(t));
    t.kind = TYPE_INVALID;
    t.tag = TAG_NONE;
    t.primitiveType = TOKEN_VOID;
    t.alignOverride = 0;
    t.hasAlignOverride = false;
    return t;
}

static void skip_gnu_attribute_specifier(Parser* parser) {
    if (!parser || parser->currentToken.type != TOKEN_IDENTIFIER || !parser->currentToken.value) {
        return;
    }
    if (strcmp(parser->currentToken.value, "__attribute__") != 0) {
        return;
    }
    advance(parser); // consume __attribute__
    if (parser->currentToken.type != TOKEN_LPAREN) {
        return;
    }
    int depth = 0;
    while (parser->currentToken.type != TOKEN_EOF) {
        if (parser->currentToken.type == TOKEN_LPAREN) {
            depth++;
        } else if (parser->currentToken.type == TOKEN_RPAREN) {
            depth--;
            if (depth <= 0) {
                advance(parser);
                break;
            }
        }
        advance(parser);
    }
}

static bool identifierMatchesKnownType(Parser* parser, const char* name) {
    if (!parser || !parser->ctx || !name) {
        return false;
    }
    if (parserIsTypedefVisible(parser, name)) {
        return true;
    }
    if (cc_is_builtin_type(parser->ctx, name)) {
        return true;
    }
    return false;
}

static TagKind tagKindFromToken(TokenType tok) {
    switch (tok) {
        case TOKEN_STRUCT: return TAG_STRUCT;
        case TOKEN_UNION:  return TAG_UNION;
        case TOKEN_ENUM:   return TAG_ENUM;
        default:           return TAG_NONE;
    }
}

static bool tagIsKnown(Parser* parser, TagKind tag, const char* name) {
    if (!parser || !parser->ctx || tag == TAG_NONE || !name) {
        return false;
    }
    switch (tag) {
        case TAG_STRUCT:
            return cc_has_tag(parser->ctx, CC_TAG_STRUCT, name);
        case TAG_UNION:
            return cc_has_tag(parser->ctx, CC_TAG_UNION, name);
        case TAG_ENUM:
            return cc_has_tag(parser->ctx, CC_TAG_ENUM, name);
        case TAG_NONE:
        default:
            return false;
    }
}

typedef struct PointerQuals {
    bool isConst;
    bool isVolatile;
    bool isRestrict;
} PointerQuals;

static bool parser_allows_atomic_keyword(Parser* parser) {
    if (!parser || !parser->ctx) return false;
    if (cc_compat_relaxed_atomic_enabled(parser->ctx)) return true;
    CCDialect dialect = cc_get_language_dialect(parser->ctx);
    return dialect == CC_DIALECT_C11 || dialect == CC_DIALECT_C17;
}

static PointerQuals consumePointerQualifiers(Parser* parser) {
    PointerQuals quals = {0};
    while (parser->currentToken.type == TOKEN_CONST ||
           parser->currentToken.type == TOKEN_VOLATILE ||
           parser->currentToken.type == TOKEN_RESTRICT ||
           parser->currentToken.type == TOKEN_ATOMIC) {
        if (parser->currentToken.type == TOKEN_ATOMIC) {
            if (!parser_allows_atomic_keyword(parser)) {
                printParseError("_Atomic is not supported yet", parser);
                markParserFatalError(parser);
            }
            advance(parser);
            continue;
        }
        if (parser->currentToken.type == TOKEN_CONST) {
            quals.isConst = true;
        } else if (parser->currentToken.type == TOKEN_VOLATILE) {
            quals.isVolatile = true;
        } else if (parser->currentToken.type == TOKEN_RESTRICT) {
            quals.isRestrict = true;
        }
        advance(parser);
    }
    return quals;
}

static void consumeTypeAttributes(Parser* parser, ParsedType* type) {
    if (!parser || !type) return;
    size_t attrCount = 0;
    ASTAttribute** attrs = parserParseAttributeSpecifiers(parser, &attrCount);
    parsedTypeAdoptAttributes(type, attrs, attrCount);
}

static bool isAlignasToken(const Token* tok) {
    if (!tok || tok->type != TOKEN_IDENTIFIER || !tok->value) return false;
    return strcmp(tok->value, "_Alignas") == 0 || strcmp(tok->value, "alignas") == 0;
}

static void consumeAlignasSpecifiers(Parser* parser, ParsedType* type) {
    if (!parser || !type) return;
    while (isAlignasToken(&parser->currentToken)) {
        advance(parser); /* consume keyword */
        if (parser->currentToken.type != TOKEN_LPAREN) {
            printParseError("Expected '(' after alignas", parser);
            return;
        }
        advance(parser); /* consume '(' */
        ASTNode* expr = parseAssignmentExpression(parser);
        if (!expr) {
            printParseError("Invalid alignas argument", parser);
            return;
        }
        if (parser->currentToken.type != TOKEN_RPAREN) {
            printParseError("Expected ')' to close alignas", parser);
            return;
        }
        advance(parser); /* consume ')' */
        if (expr->type == AST_NUMBER_LITERAL && expr->valueNode.value) {
            char* endp = NULL;
            long long val = strtoll(expr->valueNode.value, &endp, 0);
            if (endp != expr->valueNode.value && val > 0) {
                size_t asSize = (size_t)val;
                if (!type->hasAlignOverride || asSize > type->alignOverride) {
                    type->alignOverride = asSize;
                }
                type->hasAlignOverride = true;
            }
        }
    }
}

static bool parseInlineEnumBody(Parser* parser,
                                ASTNode*** outMembers,
                                ASTNode*** outValues,
                                size_t* outCount) {
    if (!parser || !outMembers || !outValues || !outCount) return false;
    if (parser->currentToken.type != TOKEN_LBRACE) {
        printParseError("Expected '{' to begin enum body", parser);
        return false;
    }

    advance(parser); // consume '{'

    size_t count = 0;
    size_t capacity = 4;
    ASTNode** members = (ASTNode**)malloc(capacity * sizeof(ASTNode*));
    ASTNode** values = (ASTNode**)malloc(capacity * sizeof(ASTNode*));
    if (!members || !values) {
        free(members);
        free(values);
        return false;
    }

    while (parser->currentToken.type == TOKEN_IDENTIFIER) {
        ASTNode* memberName = createIdentifierNode(parser->currentToken.value);
        astNodeSetProvenance(memberName, &parser->currentToken);
        advance(parser); // consume member name
        size_t memberAttrCount = 0;
        ASTAttribute** memberAttrs = parserParseAttributeSpecifiers(parser, &memberAttrCount);
        if (memberAttrs) {
            astAttributeListDestroy(memberAttrs, memberAttrCount);
            free(memberAttrs);
        }
        while (parser->currentToken.type == TOKEN_IDENTIFIER &&
               parser->currentToken.value &&
               strcmp(parser->currentToken.value, "__attribute__") == 0) {
            skip_gnu_attribute_specifier(parser);
        }

        ASTNode* valueExpr = NULL;
        if (parser->currentToken.type == TOKEN_ASSIGN) {
            advance(parser); // consume '='
            valueExpr = parseAssignmentExpression(parser);
            if (!valueExpr) {
                printParseError("Invalid value expression in enum", parser);
                free(members);
                free(values);
                return false;
            }
        }

        if (count >= capacity) {
            capacity *= 2;
            members = (ASTNode**)realloc(members, capacity * sizeof(ASTNode*));
            values = (ASTNode**)realloc(values, capacity * sizeof(ASTNode*));
            if (!members || !values) {
                return false;
            }
        }

        members[count] = memberName;
        values[count] = valueExpr;
        count++;

        size_t trailingAttrCount = 0;
        ASTAttribute** trailingAttrs = parserParseAttributeSpecifiers(parser, &trailingAttrCount);
        if (trailingAttrs) {
            astAttributeListDestroy(trailingAttrs, trailingAttrCount);
            free(trailingAttrs);
        }
        while (parser->currentToken.type == TOKEN_IDENTIFIER &&
               parser->currentToken.value &&
               strcmp(parser->currentToken.value, "__attribute__") == 0) {
            skip_gnu_attribute_specifier(parser);
        }

        if (parser->currentToken.type == TOKEN_COMMA) {
            advance(parser); // continue
            if (parser->currentToken.type == TOKEN_RBRACE) {
                break;
            }
        } else if (parser->currentToken.type == TOKEN_RBRACE) {
            break;
        } else {
            printParseError("Expected ',' or '}' after enum member", parser);
            free(members);
            free(values);
            return false;
        }
    }

    if (count == 0) {
        printParseError("Enum declaration requires at least one enumerator", parser);
        free(members);
        free(values);
        return false;
    }

    if (parser->currentToken.type != TOKEN_RBRACE) {
        printParseError("Expected '}' to close enum body", parser);
        free(members);
        free(values);
        return false;
    }
    advance(parser); // consume '}'

    *outMembers = members;
    *outValues = values;
    *outCount = count;
    return true;
}

static bool isAtomicTypeKeywordToken(const Token* tok) {
    return tok && tok->type == TOKEN_ATOMIC;
}

static bool isInteropCallingConventionMarker(const Token* tok) {
    if (!tok || tok->type != TOKEN_IDENTIFIER || !tok->value) return false;
    const char* value = tok->value;
    return strcmp(value, "VKAPI_ATTR") == 0 ||
           strcmp(value, "VKAPI_CALL") == 0 ||
           strcmp(value, "VKAPI_PTR") == 0 ||
           strcmp(value, "APIENTRY") == 0 ||
           strcmp(value, "WINAPI") == 0 ||
           strcmp(value, "CALLBACK") == 0 ||
           strcmp(value, "STDMETHODCALLTYPE") == 0 ||
           strcmp(value, "__stdcall") == 0 ||
           strcmp(value, "__cdecl") == 0 ||
           strcmp(value, "__fastcall") == 0;
}

static void parsedTypeAdoptBase(ParsedType* dst, ParsedType* src) {
    if (!dst || !src) return;
    dst->kind = src->kind;
    dst->tag = src->tag;
    dst->inlineStructOrUnionDef = src->inlineStructOrUnionDef;
    dst->inlineEnumDef = src->inlineEnumDef;
    dst->isFunctionPointer = src->isFunctionPointer;
    dst->fpParamCount = src->fpParamCount;
    dst->fpParams = src->fpParams;
    dst->primitiveType = src->primitiveType;
    dst->userTypeName = src->userTypeName;
    dst->pointerDepth = src->pointerDepth;
    dst->isVLA = src->isVLA;
    dst->directlyDeclaresFunction = src->directlyDeclaresFunction;
    dst->isVariadicFunction = src->isVariadicFunction;
    dst->derivations = src->derivations;
    dst->derivationCapacity = src->derivationCapacity;
    dst->contextOwnsDerivations = src->contextOwnsDerivations;
    dst->derivationCount = src->derivationCount;
    dst->hasParamArrayInfo = src->hasParamArrayInfo;
    dst->paramArrayInfo = src->paramArrayInfo;

    src->inlineStructOrUnionDef = NULL;
    src->inlineEnumDef = NULL;
    src->isFunctionPointer = false;
    src->fpParamCount = 0;
    src->fpParams = NULL;
    src->userTypeName = NULL;
    src->pointerDepth = 0;
    src->isVLA = false;
    src->directlyDeclaresFunction = false;
    src->isVariadicFunction = false;
    src->derivations = NULL;
    src->derivationCapacity = 0;
    src->contextOwnsDerivations = false;
    src->derivationCount = 0;
    src->hasParamArrayInfo = false;
}

/* Storage can surround qualifiers and the base type. TLS uses the existing
 * GNU lowering, but the standard spelling is admitted only in C11/C17. */
static bool consumeThreadStorage(Parser* parser, ParsedType* type) {
    switch (parser->currentToken.type) {
        case TOKEN_STATIC: type->isStatic = true; break;
        case TOKEN_EXTERN: type->isExtern = true; break;
        case TOKEN_AUTO: type->isAuto = true; break;
        case TOKEN_REGISTER: type->isRegister = true; break;
        case TOKEN_THREAD_LOCAL: {
            bool gnu = parser->currentToken.value &&
                       strcmp(parser->currentToken.value, "__thread") == 0;
            CCDialect dialect = parser->ctx ? cc_get_language_dialect(parser->ctx) : CC_DIALECT_C99;
            if (!gnu && dialect != CC_DIALECT_C11 && dialect != CC_DIALECT_C17) {
                printParseError("_Thread_local requires C11 or later", parser);
                markParserFatalError(parser);
            }
            if (type->isThreadLocal) {
                printParseError("Duplicate thread-local storage specifier", parser);
                markParserFatalError(parser);
            }
            type->isThreadLocal = true;
            break;
        }
        default: return false;
    }
    advance(parser);
    return true;
}

static ParsedType parseTypeCore(Parser* parser, TypeContext ctx) {
    ParsedType type = parsedTypeDefault();
    if (!parser) {
        return type;
    }
    consumeTypeAttributes(parser, &type);
    consumeAlignasSpecifiers(parser, &type);

    // Storage class specifiers
    for (;;) {
        switch (parser->currentToken.type) {
            case TOKEN_TYPEDEF:  advance(parser); continue;
            case TOKEN_STATIC:   type.isStatic   = true; advance(parser); continue;
            case TOKEN_EXTERN:   type.isExtern   = true; advance(parser); continue;
            case TOKEN_REGISTER: type.isRegister = true; advance(parser); continue;
            case TOKEN_AUTO:     type.isAuto     = true; advance(parser); continue;
            default: break;
        }
        consumeTypeAttributes(parser, &type);
        consumeAlignasSpecifiers(parser, &type);
        consumeAlignasSpecifiers(parser, &type);
        break;
    }

    ParsedType atomicWrappedType = parsedTypeDefault();
    bool hasAtomicWrappedType = false;
    bool reportedAtomicUnsupported = false;

    // Type qualifiers / modifiers
    for (;;) {
        switch (parser->currentToken.type) {
            case TOKEN_CONST:    type.isConst    = true; advance(parser); continue;
            case TOKEN_SIGNED:   type.isSigned   = true; advance(parser); continue;
            case TOKEN_UNSIGNED: type.isUnsigned = true; advance(parser); continue;
            case TOKEN_SHORT:    type.isShort    = true; advance(parser); continue;
            case TOKEN_LONG:     type.isLong     = true; advance(parser); continue;
            case TOKEN_VOLATILE: type.isVolatile = true; advance(parser); continue;
            case TOKEN_RESTRICT: type.isRestrict = true; advance(parser); continue;
            case TOKEN_INLINE:   type.isInline   = true; advance(parser); continue;
            case TOKEN_NORETURN: advance(parser); continue;
            case TOKEN_COMPLEX:  type.isComplex  = true; advance(parser); continue;
            case TOKEN_IMAGINARY: type.isImaginary = true; advance(parser); continue;
            default: break;
        }
        if (consumeThreadStorage(parser, &type)) continue;
        if (isAtomicTypeKeywordToken(&parser->currentToken)) {
            if (!parser_allows_atomic_keyword(parser) && !reportedAtomicUnsupported) {
                printParseError("_Atomic is not supported yet", parser);
                markParserFatalError(parser);
                reportedAtomicUnsupported = true;
            }
            advance(parser); // consume _Atomic
            if (parser->currentToken.type == TOKEN_LPAREN) {
                advance(parser); // consume '('
                ParsedType inner = parseTypeCtx(parser, TYPECTX_Strict);
                if (inner.kind == TYPE_INVALID) {
                    printParseError("Expected type-name in _Atomic(...)", parser);
                    return parsedTypeDefault();
                }
                if (parser->currentToken.type != TOKEN_RPAREN) {
                    parsedTypeFree(&inner);
                    printParseError("Expected ')' to close _Atomic type-name", parser);
                    return parsedTypeDefault();
                }
                advance(parser); // consume ')'
                if (hasAtomicWrappedType) {
                    parsedTypeFree(&atomicWrappedType);
                }
                atomicWrappedType = inner;
                hasAtomicWrappedType = true;
            }
            continue;
        }
        if (isInteropCallingConventionMarker(&parser->currentToken)) {
            advance(parser);
            continue;
        }
        consumeTypeAttributes(parser, &type);
        consumeAlignasSpecifiers(parser, &type);
        consumeAlignasSpecifiers(parser, &type);
        break;
    }

    bool sawBaseType = false;

    if (hasAtomicWrappedType) {
        type.isConst |= atomicWrappedType.isConst;
        type.isSigned |= atomicWrappedType.isSigned;
        type.isUnsigned |= atomicWrappedType.isUnsigned;
        type.isShort |= atomicWrappedType.isShort;
        type.isLong |= atomicWrappedType.isLong;
        type.isComplex |= atomicWrappedType.isComplex;
        type.isImaginary |= atomicWrappedType.isImaginary;
        type.isVolatile |= atomicWrappedType.isVolatile;
        type.isRestrict |= atomicWrappedType.isRestrict;
        type.isInline |= atomicWrappedType.isInline;
        type.alignOverride = atomicWrappedType.alignOverride;
        type.hasAlignOverride = atomicWrappedType.hasAlignOverride;
        parsedTypeAdoptBase(&type, &atomicWrappedType);
        parsedTypeFree(&atomicWrappedType);
        sawBaseType = true;
    } else if (isPrimitiveTypeToken(parser->currentToken.type)) {
        type.kind = TYPE_PRIMITIVE;
        type.primitiveType = parser->currentToken.type;
        advance(parser);
        sawBaseType = true;

        /* Handle chains like 'long int' or 'unsigned long' by
           consuming any additional primitive specifiers that follow.
           We don't currently differentiate the combined form, but
           skipping the extra tokens keeps the parser in sync. */
        while (isPrimitiveTypeToken(parser->currentToken.type)) {
            advance(parser);
        }
    } else if (parser->currentToken.type == TOKEN_STRUCT ||
               parser->currentToken.type == TOKEN_UNION ||
               parser->currentToken.type == TOKEN_ENUM) {
        TokenType tagToken = parser->currentToken.type;
        TagKind tag = tagKindFromToken(tagToken);
        advance(parser); // consume keyword

        consumeTypeAttributes(parser, &type);

        char* tagName = NULL;
        int tagLine = parser->currentToken.line;
        if (parser->currentToken.type == TOKEN_IDENTIFIER) {
            tagName = strdup(parser->currentToken.value);
            advance(parser);
        }

        consumeTypeAttributes(parser, &type);

        bool hasBody = parser->currentToken.type == TOKEN_LBRACE &&
                       (tagToken == TOKEN_STRUCT || tagToken == TOKEN_UNION);
        bool hasEnumBody = parser->currentToken.type == TOKEN_LBRACE &&
                           tagToken == TOKEN_ENUM;
        if (hasBody) {
            advance(parser); // consume '{'
            size_t fieldCount = 0;
            bool hasFlexible = false;
            ASTNode** fields = parseStructOrUnionFields(parser, &fieldCount, &hasFlexible);
            if (parser->currentToken.type != TOKEN_RBRACE) {
                printParseError("Expected '}' to close struct/union body", parser);
                return parsedTypeDefault();
            }
            advance(parser); // consume '}'

            size_t trailingAttrCount = 0;
            ASTAttribute** trailingAttrs = parserParseAttributeSpecifiers(parser, &trailingAttrCount);
            if (type.hasAlignOverride && type.alignOverride > 0) {
                char buf[32];
                snprintf(buf, sizeof(buf), "aligned(%zu)", type.alignOverride);
                ASTAttribute* alignAttr = astAttributeCreate(AST_ATTRIBUTE_SYNTAX_GNU, buf);
                if (alignAttr) {
                    ASTAttribute** list = (ASTAttribute**)malloc(sizeof(ASTAttribute*));
                    if (list) {
                        list[0] = alignAttr;
                        astAttributeListAppend(&trailingAttrs, &trailingAttrCount, list, 1);
                    } else {
                        astAttributeDestroy(alignAttr);
                    }
                }
            }
            if (type.hasAlignOverride && type.alignOverride > 0) {
                char buf[32];
                snprintf(buf, sizeof(buf), "aligned(%zu)", type.alignOverride);
                ASTAttribute* alignAttr = astAttributeCreate(AST_ATTRIBUTE_SYNTAX_GNU, buf);
                if (alignAttr) {
                    ASTAttribute** list = (ASTAttribute**)malloc(sizeof(ASTAttribute*));
                    if (list) {
                        list[0] = alignAttr;
                        astAttributeListAppend(&trailingAttrs, &trailingAttrCount, list, 1);
                    } else {
                        astAttributeDestroy(alignAttr);
                    }
                }
            }

            if (!tagName) {
                char buffer[64];
                unsigned long long anonId = parser ? parser->anonTagCounter++ : 0ULL;
                snprintf(buffer, sizeof(buffer), "__anon_%s_%llu_%d",
                         tagToken == TOKEN_STRUCT ? "struct" : "union",
                         anonId,
                         parser->currentToken.line);
                tagName = strdup(buffer);
            }

            ASTNodeType defType = (tagToken == TOKEN_STRUCT)
                                   ? AST_STRUCT_DEFINITION
                                   : AST_UNION_DEFINITION;
            ASTNode* def = createStructOrUnionDefinitionNode(defType,
                                                             tagName ? tagName : "",
                                                             fields,
                                                             fieldCount);
            if (def) {
                def->line = tagLine;
                if (def->structDef.structName) def->structDef.structName->line = tagLine;
                def->structDef.hasFlexibleArray = hasFlexible;
                astNodeCloneTypeAttributes(def, &type);
                astNodeAppendAttributes(def, trailingAttrs, trailingAttrCount);
                trailingAttrs = NULL;
                trailingAttrCount = 0;
            } else {
                astAttributeListDestroy(trailingAttrs, trailingAttrCount);
                free(trailingAttrs);
            }

            type.tag = tag;
            type.kind = (tagToken == TOKEN_STRUCT) ? TYPE_STRUCT : TYPE_UNION;
            type.userTypeName = tagName ? strdup(tagName) : NULL;
            type.inlineStructOrUnionDef = def;
            sawBaseType = true;
            if (parser->ctx && tagName) {
                cc_add_tag(parser->ctx,
                           tagToken == TOKEN_STRUCT ? CC_TAG_STRUCT : CC_TAG_UNION,
                           tagName);
            }
            consumeTypeAttributes(parser, &type);
            consumeAlignasSpecifiers(parser, &type);
        } else if (hasEnumBody) {
            ASTNode** members = NULL;
            ASTNode** values = NULL;
            size_t count = 0;
            if (!parseInlineEnumBody(parser, &members, &values, &count)) {
                return parsedTypeDefault();
            }

            size_t trailingAttrCount = 0;
            ASTAttribute** trailingAttrs = parserParseAttributeSpecifiers(parser, &trailingAttrCount);

            if (!tagName) {
                char buffer[64];
                unsigned long long anonId = parser ? parser->anonTagCounter++ : 0ULL;
                snprintf(buffer, sizeof(buffer), "__anon_enum_%llu_%d", anonId, tagLine);
                tagName = strdup(buffer);
            }

            ASTNode* def = createEnumDefinitionNode(tagName ? tagName : "", members, values, count);
            if (def) {
                def->line = tagLine;
                if (def->enumDef.enumName) def->enumDef.enumName->line = tagLine;
                astNodeAppendAttributes(def, trailingAttrs, trailingAttrCount);
                trailingAttrs = NULL;
                trailingAttrCount = 0;
            } else {
                astAttributeListDestroy(trailingAttrs, trailingAttrCount);
                free(trailingAttrs);
            }

            type.tag = tag;
            type.kind = TYPE_ENUM;
            type.userTypeName = tagName ? strdup(tagName) : NULL;
            type.inlineEnumDef = def;
            sawBaseType = true;
            if (parser->ctx && tagName) {
                cc_add_tag(parser->ctx, CC_TAG_ENUM, tagName);
            }
            consumeTypeAttributes(parser, &type);
            consumeAlignasSpecifiers(parser, &type);
        } else {
            if (!tagName) {
                if (ctx == TYPECTX_Declaration) {
                    printParseError("Expected identifier after aggregate keyword", parser);
                }
                return parsedTypeDefault();
            }

            if (ctx != TYPECTX_Declaration && !tagIsKnown(parser, tag, tagName)) {
                free(tagName);
                return parsedTypeDefault();
            }

            type.tag = tag;
            type.userTypeName = tagName;
            switch (tag) {
                case TAG_STRUCT: type.kind = TYPE_STRUCT; break;
                case TAG_UNION:  type.kind = TYPE_UNION;  break;
                case TAG_ENUM:   type.kind = TYPE_ENUM;   break;
                case TAG_NONE:
                default:
                    type.kind = TYPE_NAMED;
                    break;
            }
            sawBaseType = true;
        }
    } else if (!sawBaseType && parser->currentToken.type == TOKEN_IDENTIFIER &&
               parser->currentToken.value &&
               strcmp(parser->currentToken.value, "__int128") == 0) {
        /* Normalize the GNU spelling to the existing signed/unsigned 128-bit
         * carriers so every semantic and lowering consumer sees the same type. */
        advance(parser);
        while (parser->currentToken.type == TOKEN_SIGNED ||
               parser->currentToken.type == TOKEN_UNSIGNED) {
            if (parser->currentToken.type == TOKEN_SIGNED) type.isSigned = true;
            else type.isUnsigned = true;
            advance(parser);
        }
        if (type.isShort || type.isLong || type.isComplex || type.isImaginary ||
            (type.isSigned && type.isUnsigned)) {
            printParseError("Invalid specifiers for __int128", parser);
            markParserFatalError(parser);
            return parsedTypeDefault();
        }
        type.kind = TYPE_NAMED;
        type.userTypeName = strdup(type.isUnsigned ? "__uint128_t" : "__int128_t");
        sawBaseType = true;
    } else if (!sawBaseType && parser->currentToken.type == TOKEN_IDENTIFIER) {
        const char* ident = parser->currentToken.value;
        bool hasTypeModifiers =
            type.isUnsigned || type.isSigned || type.isShort || type.isLong;
        bool known = (!hasTypeModifiers) && identifierMatchesKnownType(parser, ident);
        bool hiddenTypedef = parser->ctx &&
                             cc_is_typedef(parser->ctx, ident) &&
                             !parserIsTypedefVisible(parser, ident);

        if (!known) {
            if (hiddenTypedef) {
                if (ctx == TYPECTX_Declaration) {
                    printParseError("type name hidden by ordinary identifier", parser);
                    markParserFatalError(parser);
                }
                return parsedTypeDefault();
            }
            if (ctx != TYPECTX_Declaration) {
                return parsedTypeDefault();
            }

            if (hasTypeModifiers) {
                // Treat combinations like "unsigned long" as integral types without
                // consuming the following identifier (likely the declarator name).
                type.kind = TYPE_PRIMITIVE;
                type.primitiveType = TOKEN_INT;
                sawBaseType = true;
            } else {
                type.kind = TYPE_NAMED;
                type.userTypeName = strdup(ident);
                advance(parser);
                sawBaseType = true;
            }
        } else {
            type.kind = TYPE_NAMED;
            type.userTypeName = strdup(ident);
            advance(parser);
            sawBaseType = true;
        }
    } else if (type.isUnsigned || type.isSigned || type.isShort || type.isLong || type.isComplex || type.isImaginary) {
        // Modifier with implicit int
        type.kind = TYPE_PRIMITIVE;
        type.primitiveType = TOKEN_INT;
        if (type.isComplex || type.isImaginary) {
            type.primitiveType = TOKEN_DOUBLE; // _Complex/_Imaginary without explicit base defaults to double
        }
        sawBaseType = true;
    } else {
        if (ctx == TYPECTX_Declaration) {
            printParseError("Expected type name", parser);
        }
        return type;
    }

    // Trailing qualifiers (e.g., "char const *p")
    for (;;) {
        switch (parser->currentToken.type) {
            case TOKEN_CONST:    type.isConst    = true; advance(parser); continue;
            case TOKEN_VOLATILE: type.isVolatile = true; advance(parser); continue;
            case TOKEN_RESTRICT: type.isRestrict = true; advance(parser); continue;
            case TOKEN_NORETURN: advance(parser); continue;
            case TOKEN_COMPLEX:  type.isComplex  = true; advance(parser); continue;
            case TOKEN_IMAGINARY: type.isImaginary = true; advance(parser); continue;
            default: break;
        }
        if (consumeThreadStorage(parser, &type)) continue;
        if (isAtomicTypeKeywordToken(&parser->currentToken)) {
            if (!parser_allows_atomic_keyword(parser) && !reportedAtomicUnsupported) {
                printParseError("_Atomic is not supported yet", parser);
                markParserFatalError(parser);
                reportedAtomicUnsupported = true;
            }
            advance(parser); // allow trailing/qualifier-style _Atomic
            continue;
        }
        if (isInteropCallingConventionMarker(&parser->currentToken)) {
            advance(parser);
            continue;
        }
        consumeTypeAttributes(parser, &type);
        break;
    }

    // Full declarators must apply their suffixes before their pointer chain.
    if (ctx == TYPECTX_Strict) {
        while (parser->currentToken.type == TOKEN_ASTERISK ||
               (parser->ctx && cc_compat_block_pointers_enabled(parser->ctx) &&
                parser->currentToken.type == TOKEN_BITWISE_XOR)) {
            advance(parser);
            PointerQuals quals = consumePointerQualifiers(parser);
            if (!parsedTypeAppendPointer(&type)) {
                return parsedTypeDefault();
            }
            if (type.derivationCount > 0) {
                TypeDerivation* slot = &type.derivations[type.derivationCount - 1];
                slot->as.pointer.isConst = quals.isConst;
                slot->as.pointer.isVolatile = quals.isVolatile;
                slot->as.pointer.isRestrict = quals.isRestrict;
            }
        }
    }

    if (!sawBaseType) {
        return parsedTypeDefault();
    }
    consumeTypeAttributes(parser, &type);
    consumeAlignasSpecifiers(parser, &type);

    return type;
}

ParsedType parseTypeCtx(Parser* parser, TypeContext ctx) {
    ProfilerScope scope = profiler_begin("parser_parse_type_ctx");
    profiler_record_value("parser_count_parse_type_ctx", 1);
    if (ctx != TYPECTX_Declaration) {
        profiler_record_value("parser_count_parse_type_ctx_strict", 1);
    } else if (ctx == TYPECTX_Declaration) {
        profiler_record_value("parser_count_parse_type_ctx_declaration", 1);
    }
    ParsedType type = parseTypeCore(parser, ctx);
    profiler_end(scope);
    return type;
}

ParsedType parseType(Parser* parser) {
    return parseTypeCore(parser, TYPECTX_Declaration);
}
