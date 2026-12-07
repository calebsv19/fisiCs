// SPDX-License-Identifier: Apache-2.0

#include "Preprocessor/macro_expander_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include "Lexer/lexer.h"

static bool token_is_defined_operand_context(const Token* tokens, size_t index) {
    if (!tokens) return false;
    if (index > 0 &&
        tokens[index - 1].type == TOKEN_IDENTIFIER &&
        tokens[index - 1].value &&
        strcmp(tokens[index - 1].value, "defined") == 0) {
        return true;
    }
    if (index > 1 &&
        tokens[index - 1].type == TOKEN_LPAREN &&
        tokens[index - 2].type == TOKEN_IDENTIFIER &&
        tokens[index - 2].value &&
        strcmp(tokens[index - 2].value, "defined") == 0) {
        return true;
    }
    return false;
}

void macro_expander_set_builtins(MacroExpander* expander, PPBuiltinState state) {
    if (!expander) return;
    expander->builtins = state;
}

static bool emit_builtin_literal(PPTokenBuffer* dest,
                                 const Token* tok,
                                 TokenType type,
                                 const char* text) {
    Token clone = token_clone(tok);
    clone.type = type;
    if (clone.value) free(clone.value);
    clone.value = text ? pp_strdup(text) : NULL;
    clone.ownsValue = clone.value != NULL;
    clone.macroDefinition = empty_range();
    clone.macroCallSite = tok ? tok->location : empty_range();
    if (!pp_token_buffer_append(dest, clone)) {
        token_free(&clone);
        return false;
    }
    return true;
}

static int token_builtin_spelling_line(const Token* tok, const SourceRange* loc) {
    if (tok && range_is_initialized(&tok->macroCallSite)) {
        return loc ? loc->start.line : tok->macroCallSite.start.line;
    }
    if (tok && tok->spellingLine > 0) return tok->spellingLine;
    return loc ? loc->start.line : 0;
}

static bool handle_builtin_identifier(MacroExpander* expander,
                                      const Token* tok,
                                      PPTokenBuffer* out) {
    if (!tok || tok->type != TOKEN_IDENTIFIER || !tok->value) return false;
    const char* name = tok->value;
    const SourceRange* loc = range_is_initialized(&tok->macroCallSite)
        ? &tok->macroCallSite
        : &tok->location;
    if (strcmp(name, "__FILE__") == 0) {
        const char* file = loc->start.file ? loc->start.file : expander->builtins.baseFile;
        if (expander->builtins.lineRemapActive &&
            *expander->builtins.lineRemapActive &&
            expander->builtins.logicalFile &&
            *expander->builtins.logicalFile) {
            file = *expander->builtins.logicalFile;
        }
        return emit_builtin_literal(out, tok, TOKEN_STRING, file ? file : "");
    }
    if (strcmp(name, "__LINE__") == 0) {
        char buffer[32];
        int line = token_builtin_spelling_line(tok, loc);
        if (expander->builtins.lineRemapActive &&
            *expander->builtins.lineRemapActive &&
            expander->builtins.lineOffset) {
            line += *expander->builtins.lineOffset;
            if (line < 1) line = 1;
        }
        snprintf(buffer, sizeof(buffer), "%d", line);
        return emit_builtin_literal(out, tok, TOKEN_NUMBER, buffer);
    }
    if (strcmp(name, "__BASE_FILE__") == 0) {
        const char* file = expander->builtins.baseFile;
        return emit_builtin_literal(out, tok, TOKEN_STRING, file ? file : "");
    }
    if (strcmp(name, "__COUNTER__") == 0) {
        int value = expander->builtins.counter ? *expander->builtins.counter : 0;
        if (expander->builtins.counter) {
            (*expander->builtins.counter)++;
        }
        char buffer[32];
        snprintf(buffer, sizeof(buffer), "%d", value);
        return emit_builtin_literal(out, tok, TOKEN_NUMBER, buffer);
    }
    if (strcmp(name, "__DATE__") == 0) {
        const char* date = expander->builtins.dateString ? expander->builtins.dateString : "";
        return emit_builtin_literal(out, tok, TOKEN_STRING, date);
    }
    if (strcmp(name, "__TIME__") == 0) {
        const char* timeStr = expander->builtins.timeString ? expander->builtins.timeString : "";
        return emit_builtin_literal(out, tok, TOKEN_STRING, timeStr);
    }
    return false;
}


static ssize_t macro_param_index(const MacroDefinition* def, const char* name) {
    if (!def || !name) return -1;
    for (size_t i = 0; i < def->params.count; ++i) {
        if (def->params.names && def->params.names[i] &&
            strcmp(def->params.names[i], name) == 0) {
            return (ssize_t)i;
        }
    }
    return -1;
}

static Token make_simple_token(TokenType type, const char* text, SourceRange origin) {
    Token tok = {0};
    tok.type = type;
    tok.value = text ? pp_strdup(text) : NULL;
    tok.ownsValue = tok.value != NULL;
    tok.line = origin.start.line;
    tok.spellingLine = origin.start.line;
    tok.spellingColumn = origin.start.column;
    tok.location = origin;
    tok.macroCallSite = empty_range();
    tok.macroDefinition = empty_range();
    return tok;
}

static bool append_argument_tokens(PPTokenBuffer* dest, const PPTokenBuffer* arg) {
    if (!dest || !arg) return true;
    for (size_t i = 0; i < arg->count; ++i) {
        if (!pp_token_buffer_append_clone(dest, &arg->tokens[i])) {
            return false;
        }
    }
    return true;
}

static bool append_variadic_tokens(PPTokenBuffer* dest,
                                   const MacroArgPack* pack,
                                   bool useRaw,
                                   SourceRange origin) {
    if (!pack || pack->variadicCount == 0) {
        return true;
    }
    bool first = true;
    for (size_t i = 0; i < pack->variadicCount; ++i) {
        const PPTokenBuffer* buf = useRaw
            ? &pack->variadics[i].raw
            : &pack->variadics[i].expanded;
        if (!first) {
            Token comma = make_simple_token(TOKEN_COMMA, ",", origin);
            comma.hasLeadingSpace = pack->variadics[i - 1].spaceBeforeComma;
            if (!pp_token_buffer_append(dest, comma)) {
                return false;
            }
        }
        if (!append_argument_tokens(dest, buf)) {
            return false;
        }
        first = false;
    }
    return true;
}

static const char* token_text(const Token* tok) {
    return (tok && tok->value) ? tok->value : "";
}

static bool append_stringified_argument(PPTokenBuffer* dest,
                                        const MacroArg* arg,
                                        SourceRange origin) {
    size_t totalLen = 0;
    if (arg) {
        for (size_t i = 0; i < arg->raw.count; ++i) {
            const char* text = token_text(&arg->raw.tokens[i]);
            size_t len = strlen(text);
            size_t extraEscapes = 0;
            for (size_t j = 0; j < len; ++j) {
                if (text[j] == '\\' || text[j] == '"') {
                    extraEscapes++;
                }
            }
            totalLen += len + extraEscapes;
            if (i && arg->raw.tokens[i].hasLeadingSpace) {
                totalLen += 1; // space
            }
        }
    }
    char* buffer = (char*)malloc(totalLen + 1);
    if (!buffer) {
        return false;
    }
    char* ptr = buffer;
    if (arg) {
        for (size_t i = 0; i < arg->raw.count; ++i) {
            if (i && arg->raw.tokens[i].hasLeadingSpace) {
                *ptr++ = ' ';
            }
            const char* text = token_text(&arg->raw.tokens[i]);
            for (const char* c = text; *c; ++c) {
                if (*c == '\\' || *c == '"') {
                    *ptr++ = '\\';
                }
                *ptr++ = *c;
            }
        }
    }
    *ptr = '\0';

    Token stringTok = make_simple_token(TOKEN_STRING, buffer, origin);
    free(buffer);
    return pp_token_buffer_append(dest, stringTok);
}

static bool stringify_variadic_arguments(PPTokenBuffer* dest,
                                         const MacroArgPack* pack,
                                         SourceRange origin) {
    MacroArg temp;
    macro_arg_init(&temp);

    if (!append_variadic_tokens(&temp.raw, pack, true, origin)) {
        macro_arg_destroy(&temp);
        return false;
    }

    bool ok = append_stringified_argument(dest, &temp, origin);
    macro_arg_destroy(&temp);
    return ok;
}

static bool relex_single_token(const char* text, SourceRange origin, Token* out) {
    if (!text || !out) return false;
    Lexer lexer;
    initLexer(&lexer, text, "<macro paste>", false);
    lexer.preprocessingNumbers = true;
    Token first = getNextToken(&lexer);
    if (first.type == TOKEN_EOF) {
        destroyLexer(&lexer);
        return false;
    }
    Token second = getNextToken(&lexer);
    if (second.type != TOKEN_EOF) {
        token_free(&first);
        destroyLexer(&lexer);
        return false;
    }
    first.location = origin;
    first.line = origin.start.line;
    first.spellingLine = origin.start.line;
    first.spellingColumn = origin.start.column;
    first.macroCallSite = empty_range();
    first.macroDefinition = empty_range();
    *out = first;
    destroyLexer(&lexer);
    return true;
}

static bool apply_token_paste(PPTokenBuffer* buffer, SourceRange origin) {
    if (!buffer || buffer->count == 0) {
        return true;
    }
    PPTokenBuffer result = {0};
    bool hasPending = false;
    Token pending = {0};

    for (size_t i = 0; i < buffer->count; ++i) {
        const Token* tok = &buffer->tokens[i];
        if (tok->type == TOKEN_DOUBLE_HASH) {
            if (!hasPending) {
                continue;
            }
            size_t nextIndex = i + 1;
            while (nextIndex < buffer->count &&
                   buffer->tokens[nextIndex].type == TOKEN_DOUBLE_HASH) {
                nextIndex++;
            }
            if (nextIndex >= buffer->count) {
                if (pending.type == TOKEN_COMMA) {
                    token_free(&pending);
                    hasPending = false;
                }
                continue;
            }
            const Token* rightTok = &buffer->tokens[nextIndex];
            const char* leftText = token_text(&pending);
            const char* rightText = token_text(rightTok);
            size_t len = strlen(leftText) + strlen(rightText) + 1;
            char* combined = (char*)malloc(len);
            if (!combined) {
                if (hasPending) token_free(&pending);
                pp_token_buffer_release(&result);
                return false;
            }
            snprintf(combined, len, "%s%s", leftText, rightText);

            SourceRange pasteOrigin = range_is_initialized(&pending.macroCallSite)
                ? pending.macroCallSite
                : (range_is_initialized(&rightTok->macroCallSite)
                    ? rightTok->macroCallSite
                    : origin);
            Token relexed;
            if (!relex_single_token(combined, pasteOrigin, &relexed)) {
                free(combined);
                if (hasPending) token_free(&pending);
                pp_token_buffer_release(&result);
                return false;
            }
            free(combined);
            relexed.hasLeadingSpace = pending.hasLeadingSpace;
            relexed.macroCallSite = pasteOrigin;
            token_free(&pending);
            pending = relexed;
            hasPending = true;
            i = nextIndex;
            continue;
        }

        if (hasPending) {
            if (!pp_token_buffer_append(&result, pending)) {
                token_free(&pending);
                pp_token_buffer_release(&result);
                return false;
            }
            hasPending = false;
        }
        pending = token_clone(tok);
        hasPending = true;
    }

    if (hasPending) {
        if (!pp_token_buffer_append(&result, pending)) {
            token_free(&pending);
            pp_token_buffer_release(&result);
            return false;
        }
    }

    pp_token_buffer_release(buffer);
    *buffer = result;
    return true;
}

static bool substitute_macro(MacroExpander* expander,
                             const MacroDefinition* def,
                             const MacroArgPack* args,
                             SourceRange callSite,
                             bool hasLeadingSpace,
                             PPTokenBuffer* out) {
    PPTokenBuffer working = {0};
    (void)expander;

    for (size_t i = 0; i < def->body.count; ++i) {
        const Token* tok = &def->body.tokens[i];

        if (def->kind == MACRO_FUNCTION && args && tok->type == TOKEN_HASH) {
            if (i + 1 < def->body.count) {
                const Token* next = &def->body.tokens[i + 1];
                if (next->type == TOKEN_IDENTIFIER) {
                    ssize_t index = macro_param_index(def, next->value);
                    if (index >= 0) {
                        bool ok = append_stringified_argument(&working,
                                                              &args->positionals[index],
                                                              callSite);
                        if (!ok) {
                            pp_token_buffer_release(&working);
                            return false;
                        }
                        i++;
                        continue;
                    }
                    if (def->params.variadic && strcmp(next->value, "__VA_ARGS__") == 0) {
                        if (!stringify_variadic_arguments(&working, args, callSite)) {
                            pp_token_buffer_release(&working);
                            return false;
                        }
                        i++;
                        continue;
                    }
                }
            }
        }

        if (def->kind == MACRO_FUNCTION && args && tok->type == TOKEN_IDENTIFIER) {
            if (def->params.variadic &&
                def->params.hasVaOpt &&
                tok->value &&
                strcmp(tok->value, "__VA_OPT__") == 0) {
                // Expect a parenthesized sequence after __VA_OPT__
                if (i + 1 < def->body.count && def->body.tokens[i + 1].type == TOKEN_LPAREN) {
                    size_t start = i + 2;
                    size_t j = i + 2;
                    int depth = 1;
                    for (; j < def->body.count; ++j) {
                        if (def->body.tokens[j].type == TOKEN_LPAREN) depth++;
                        else if (def->body.tokens[j].type == TOKEN_RPAREN) {
                            depth--;
                            if (depth == 0) {
                                break;
                            }
                        }
                    }
                    if (depth == 0 && j > start) {
                        if (args->variadicCount > 0) {
                            MacroDefinition inner = *def;
                            inner.body.tokens = def->body.tokens + start;
                            inner.body.count = j - start;
                            PPTokenBuffer optOut = {0};
                            bool ok = substitute_macro(expander, &inner, args, callSite, tok->hasLeadingSpace, &optOut);
                            if (!ok) {
                                pp_token_buffer_release(&working);
                                return false;
                            }
                            if (!append_argument_tokens(&working, &optOut)) {
                                pp_token_buffer_release(&optOut);
                                pp_token_buffer_release(&working);
                                return false;
                            }
                            pp_token_buffer_release(&optOut);
                        }
                        i = j; // skip to closing paren
                        continue;
                    }
                }
                // If malformed, fall through and treat as identifier.
            }
            ssize_t index = macro_param_index(def, tok->value);
            bool adjacentPaste = false;
            bool definedOperandContext = false;
            if (index >= 0) {
                if (i > 0 &&
                    def->body.tokens[i - 1].type == TOKEN_IDENTIFIER &&
                    def->body.tokens[i - 1].value &&
                    strcmp(def->body.tokens[i - 1].value, "defined") == 0) {
                    definedOperandContext = true;
                } else if (i > 1 &&
                           def->body.tokens[i - 1].type == TOKEN_LPAREN &&
                           def->body.tokens[i - 2].type == TOKEN_IDENTIFIER &&
                           def->body.tokens[i - 2].value &&
                           strcmp(def->body.tokens[i - 2].value, "defined") == 0) {
                    definedOperandContext = true;
                }
                if ((i + 1 < def->body.count &&
                     def->body.tokens[i + 1].type == TOKEN_DOUBLE_HASH) ||
                    (i > 0 && def->body.tokens[i - 1].type == TOKEN_DOUBLE_HASH)) {
                    adjacentPaste = true;
                }
                const PPTokenBuffer* buffer = (adjacentPaste || definedOperandContext)
                    ? &args->positionals[index].raw
                    : &args->positionals[index].expanded;
                size_t first = working.count;
                if (!append_argument_tokens(&working, buffer)) {
                    pp_token_buffer_release(&working);
                    return false;
                }
                if (first < working.count) working.tokens[first].hasLeadingSpace = tok->hasLeadingSpace;
                continue;
            }
            if (def->params.variadic && strcmp(tok->value, "__VA_ARGS__") == 0) {
                bool leftPaste = (i > 0 && def->body.tokens[i - 1].type == TOKEN_DOUBLE_HASH);
                bool rightPaste = (i + 1 < def->body.count &&
                                   def->body.tokens[i + 1].type == TOKEN_DOUBLE_HASH);
                bool gnuCommaVariadic =
                    leftPaste &&
                    i > 1 &&
                    def->body.tokens[i - 2].type == TOKEN_COMMA;

                adjacentPaste = leftPaste || rightPaste;

                if (gnuCommaVariadic) {
                    // GNU comma elision depends on absence, not token emptiness:
                    // an explicitly empty (or expands-to-empty) argument is retained
                    // in the pack, whereas an omitted tail has no variadic slots.
                    pp_token_buffer_pop_if_type(&working, TOKEN_DOUBLE_HASH);
                    if (args->variadicCount == 0) {
                        pp_token_buffer_pop_if_type(&working, TOKEN_COMMA);
                    }
                    if (!append_variadic_tokens(&working, args, rightPaste, callSite)) {
                        pp_token_buffer_release(&working);
                        return false;
                    }
                    continue;
                }

                size_t first = working.count;
                if (!append_variadic_tokens(&working, args, adjacentPaste, callSite)) {
                    pp_token_buffer_release(&working);
                    return false;
                }
                if (first < working.count) working.tokens[first].hasLeadingSpace = tok->hasLeadingSpace;
                continue;
            }
        }

        if (!pp_token_buffer_append_clone(&working, tok)) {
            pp_token_buffer_release(&working);
            return false;
        }
    }

    if (!apply_token_paste(&working, callSite)) {
        pp_token_buffer_release(&working);
        return false;
    }

    for (size_t i = 0; i < working.count; ++i) {
        if (!range_is_initialized(&working.tokens[i].macroCallSite)) {
            working.tokens[i].macroCallSite = callSite;
        }
        if (!range_is_initialized(&working.tokens[i].macroDefinition)) {
            working.tokens[i].macroDefinition = def->definitionRange;
        }
    }

    if (working.count) working.tokens[0].hasLeadingSpace = hasLeadingSpace;
    *out = working;
    return true;
}

static bool append_buffer(PPTokenBuffer* dest, const PPTokenBuffer* src) {
    if (!dest || !src) return true;
    for (size_t i = 0; i < src->count; ++i) {
        if (!pp_token_buffer_append_clone(dest, &src->tokens[i])) {
            return false;
        }
    }
    return true;
}

static bool try_expand_function_like_alias_boundary(MacroExpander* expander,
                                                    const Token* input,
                                                    size_t count,
                                                    size_t currentIndex,
                                                    const PPTokenBuffer* expandedObjectLike,
                                                    PPTokenBuffer* outTokens,
                                                    bool* handled,
                                                    size_t* consumedIndex) {
    if (handled) *handled = false;
    if (consumedIndex) *consumedIndex = currentIndex;
    if (!expander || !expander->table || !expandedObjectLike || !outTokens) return true;
    if (expandedObjectLike->count == 0) return true;
    if (currentIndex + 1 >= count || input[currentIndex + 1].type != TOKEN_LPAREN) return true;

    const Token* callee = &expandedObjectLike->tokens[expandedObjectLike->count - 1];
    if (callee->type != TOKEN_IDENTIFIER || !callee->value) return true;

    const MacroDefinition* def = macro_table_lookup(expander->table, callee->value);
    if (!def || def->kind != MACRO_FUNCTION) return true;
    if (macro_table_is_expanding(expander->table, def->name)) return true;

    SourceRange callRange = range_is_initialized(&callee->macroCallSite)
        ? callee->macroCallSite
        : callee->location;
    size_t cursor = currentIndex + 2;
    PPArgumentList rawArgs;
    pp_argument_list_init(&rawArgs);
    bool parsed = parse_macro_argument_tokens(input, count, &cursor, &rawArgs, def);
    if (!parsed) {
        pp_argument_list_destroy(&rawArgs);
        return expander->lastError.kind == ME_ERR_NONE;
    }

    MacroArgPack pack;
    bool built = build_macro_arg_pack(expander, def, &rawArgs, &pack, callRange);
    if (!built) {
        pp_argument_list_destroy(&rawArgs);
        return expander->lastError.kind == ME_ERR_NONE;
    }

    bool ok = false;
    if (expand_macro_arguments(expander, &pack) &&
        macro_table_push_expansion(expander->table, def, callRange, def->definitionRange)) {
        PPTokenBuffer replaced = {0};
        ok = substitute_macro(expander, def, &pack, callRange, callee->hasLeadingSpace, &replaced);
        if (ok) {
            PPTokenBuffer nested = {0};
            ok = macro_expander_expand(expander, replaced.tokens, replaced.count, &nested);
            if (ok) {
                for (size_t i = 0; ok && i + 1 < expandedObjectLike->count; ++i) {
                    ok = pp_token_buffer_append_clone(outTokens, &expandedObjectLike->tokens[i]);
                }
                if (ok) {
                    ok = append_buffer(outTokens, &nested);
                }
            }
            pp_token_buffer_release(&nested);
        }
        macro_table_pop_expansion(expander->table, def);
        pp_token_buffer_release(&replaced);
    }

    macro_arg_pack_destroy(&pack);
    pp_argument_list_destroy(&rawArgs);
    if (!ok) return false;
    if (handled) *handled = true;
    if (consumedIndex) *consumedIndex = cursor - 1;
    return true;
}

static bool try_expand_accumulated_function_boundary(MacroExpander* expander,
                                                     const Token* input,
                                                     size_t count,
                                                     size_t currentIndex,
                                                     PPTokenBuffer* outTokens,
                                                     bool* handled,
                                                     size_t* consumedIndex) {
    if (handled) *handled = false;
    if (!outTokens || outTokens->count == 0) return true;

    PPTokenBuffer tail = {
        .tokens = &outTokens->tokens[outTokens->count - 1],
        .count = 1,
        .capacity = 1,
    };
    PPTokenBuffer expanded = {0};
    bool boundaryHandled = false;
    bool ok = try_expand_function_like_alias_boundary(expander,
                                                       input,
                                                       count,
                                                       currentIndex,
                                                       &tail,
                                                       &expanded,
                                                       &boundaryHandled,
                                                       consumedIndex);
    if (ok && boundaryHandled) {
        token_free(&outTokens->tokens[outTokens->count - 1]);
        outTokens->count--;
        ok = append_buffer(outTokens, &expanded);
    }
    pp_token_buffer_release(&expanded);
    if (handled) *handled = boundaryHandled;
    return ok;
}

void macro_expander_init(MacroExpander* expander, MacroTable* table) {
    if (!expander) return;
    expander->table = table;
    expander->remainingWorkBytes = 256u * 1024u * 1024u;
    expander->builtins.baseFile = NULL;
    expander->builtins.dateString = NULL;
    expander->builtins.timeString = NULL;
    expander->builtins.counter = NULL;
    expander->builtins.logicalFile = NULL;
    expander->builtins.lineOffset = NULL;
    expander->builtins.lineRemapActive = NULL;
    expander->preserveDefinedOperands = false;
    macro_expander_clear_error(expander);
}

void macro_expander_reset(MacroExpander* expander) {
    macro_expander_clear_error(expander);
}

void macro_expander_set_preserve_defined_operands(MacroExpander* expander, bool enabled) {
    if (!expander) return;
    expander->preserveDefinedOperands = enabled;
}

MacroExpandErrorInfo macro_expander_last_error(const MacroExpander* expander) {
    MacroExpandErrorInfo empty = {0};
    if (!expander) return empty;
    return expander->lastError;
}

/* Temporary expansion buffers share the owning translation unit's budget.
 * Restore the previous owner when a nested expansion returns. */
static _Thread_local MacroExpander* activeExpansion;

bool macro_expansion_charge_token(const Token* token) {
    if (!activeExpansion) return true;
    size_t bytes = sizeof(*token) + (token->value ? strlen(token->value) + 1 : 0);
    if (bytes > activeExpansion->remainingWorkBytes) {
        activeExpansion->remainingWorkBytes = 0;
        activeExpansion->lastError.kind = ME_ERR_WORK_LIMIT;
        activeExpansion->lastError.callSite = token->location;
        return false;
    }
    activeExpansion->remainingWorkBytes -= bytes;
    return true;
}

static bool expand_tokens(MacroExpander* expander,
                           const Token* input,
                           size_t count,
                           PPTokenBuffer* outTokens) {
    if (!outTokens) return false;
    macro_expander_clear_error(expander);
    outTokens->tokens = NULL;
    outTokens->count = 0;
    outTokens->capacity = 0;
    if (!input || count == 0) {
        return true;
    }

    for (size_t i = 0; i < count; ++i) {
        const Token* tok = &input[i];

        if (tok->type != TOKEN_IDENTIFIER) {
            size_t spanStart = i;
            size_t spanEnd = i + 1;
            while (spanEnd < count) {
                const Token* spanTok = &input[spanEnd];
                if (spanTok->type == TOKEN_IDENTIFIER) {
                    break;
                }
                spanEnd++;
            }
            if (!pp_token_buffer_append_clone_span(outTokens, input + spanStart, spanEnd - spanStart)) {
                return false;
            }
            i = spanEnd - 1;
            continue;
        }

        if (expander) {
            if (handle_builtin_identifier(expander, tok, outTokens)) {
                continue;
            }
        }

        if (!expander || !expander->table) {
            if (!pp_token_buffer_append_clone(outTokens, tok)) {
                return false;
            }
            continue;
        }

        if (expander->preserveDefinedOperands &&
            token_is_defined_operand_context(input, i)) {
            if (!pp_token_buffer_append_clone(outTokens, tok)) {
                return false;
            }
            continue;
        }
        const MacroDefinition* def = macro_table_lookup(expander->table, tok->value);
        if (def && macro_table_is_expanding(expander->table, tok->value)) {
            if (!pp_token_buffer_append_clone(outTokens, tok)) {
                return false;
            }
            continue;
        }
        if (def && !macro_table_is_expanding(expander->table, tok->value)) {
            SourceRange callRange = range_is_initialized(&tok->macroCallSite)
                ? tok->macroCallSite
                : tok->location;
            if (def->kind == MACRO_OBJECT) {
                PPTokenBuffer replaced = {0};
                if (!macro_table_push_expansion(expander->table, def, callRange, def->definitionRange)) {
                    pp_token_buffer_release(&replaced);
                    return false;
                }
                bool ok = substitute_macro(expander, def, NULL, callRange, tok->hasLeadingSpace, &replaced);
                PPTokenBuffer nested = {0};
                if (ok) {
                    ok = macro_expander_expand(expander, replaced.tokens, replaced.count, &nested);
                }
                macro_table_pop_expansion(expander->table, def);
                pp_token_buffer_release(&replaced);
                if (!ok) {
                    pp_token_buffer_release(&nested);
                    return false;
                }
                bool handledCallBoundary = false;
                size_t consumedIndex = i;
                if (!try_expand_function_like_alias_boundary(expander,
                                                             input,
                                                             count,
                                                             i,
                                                             &nested,
                                                             outTokens,
                                                             &handledCallBoundary,
                                                             &consumedIndex)) {
                    pp_token_buffer_release(&nested);
                    return false;
                }
                if (handledCallBoundary) {
                    i = consumedIndex;
                    pp_token_buffer_release(&nested);
                    continue;
                }
                ok = append_buffer(outTokens, &nested);
                pp_token_buffer_release(&nested);
                if (!ok) {
                    return false;
                }
                continue;
            } else if (def->kind == MACRO_FUNCTION) {
                bool expanded = false;
                if (i + 1 < count && input[i + 1].type == TOKEN_LPAREN) {
                    size_t cursor = i + 2;
                    PPArgumentList rawArgs;
                    pp_argument_list_init(&rawArgs);
                    if (parse_macro_argument_tokens(input, count, &cursor, &rawArgs, def)) {
                        MacroArgPack pack;
                        if (build_macro_arg_pack(expander, def, &rawArgs, &pack, callRange)) {
                            if (expand_macro_arguments(expander, &pack) &&
                                macro_table_push_expansion(expander->table, def, callRange, def->definitionRange)) {
                                PPTokenBuffer replaced = {0};
                                bool crossedExternalBoundary = false;
                                bool ok = substitute_macro(expander, def, &pack, callRange, tok->hasLeadingSpace, &replaced);
                                if (ok) {
                                    PPTokenBuffer nested = {0};
                                    ok = macro_expander_expand(expander, replaced.tokens, replaced.count, &nested);
                                    if (ok) {
                                        bool handledCallBoundary = false;
                                        size_t consumedIndex = cursor - 1;
                                        ok = try_expand_function_like_alias_boundary(expander,
                                                                                     input,
                                                                                     count,
                                                                                     cursor - 1,
                                                                                     &nested,
                                                                                     outTokens,
                                                                                     &handledCallBoundary,
                                                                                     &consumedIndex);
                                        if (ok && handledCallBoundary) {
                                            crossedExternalBoundary = true;
                                            cursor = consumedIndex + 1;
                                        } else if (ok) {
                                            ok = append_buffer(outTokens, &nested);
                                        }
                                    }
                                    pp_token_buffer_release(&nested);
                                }
                                macro_table_pop_expansion(expander->table, def);
                                pp_token_buffer_release(&replaced);
                                while (ok && crossedExternalBoundary &&
                                       cursor < count && input[cursor].type == TOKEN_LPAREN) {
                                    bool handledCallBoundary = false;
                                    size_t consumedIndex = cursor - 1;
                                    ok = try_expand_accumulated_function_boundary(expander,
                                                                                  input,
                                                                                  count,
                                                                                  cursor - 1,
                                                                                  outTokens,
                                                                                  &handledCallBoundary,
                                                                                  &consumedIndex);
                                    if (!ok || !handledCallBoundary) break;
                                    cursor = consumedIndex + 1;
                                }
                                if (ok) {
                                    expanded = true;
                                    i = cursor - 1;
                                } else {
                                    macro_arg_pack_destroy(&pack);
                                    pp_argument_list_destroy(&rawArgs);
                                    return false;
                                }
                            }
                            macro_arg_pack_destroy(&pack);
                        } else if (expander->lastError.kind != ME_ERR_NONE) {
                            pp_argument_list_destroy(&rawArgs);
                            return false;
                        }
                    }
                    pp_argument_list_destroy(&rawArgs);
                }
                if (expanded) {
                    continue;
                }
            }
        }

        if (!pp_token_buffer_append_clone(outTokens, tok)) {
            return false;
        }
    }

    return true;
}

bool macro_expander_expand(MacroExpander* expander, const Token* input, size_t count,
                           PPTokenBuffer* outTokens) {
    MacroExpander* previous = activeExpansion;
    activeExpansion = expander;
    bool ok = expand_tokens(expander, input, count, outTokens);
    activeExpansion = previous;
    return ok;
}
