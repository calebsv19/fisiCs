// SPDX-License-Identifier: Apache-2.0

#include "Preprocessor/pp_expr.h"
#include "Compiler/frontend_limits.h"

#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    PPExprEvaluator* eval;
    const Token* tokens;
    size_t count;
    size_t cursor;
    size_t expressionDepth;
    bool error;
} PPExprParser;

typedef struct {
    uint64_t bits;
    bool isUnsigned;
} PPValue;

static PPValue pp_value_signed(int64_t value) {
    PPValue out;
    out.bits = (uint64_t)value;
    out.isUnsigned = false;
    return out;
}

static PPValue pp_value_unsigned(uint64_t value) {
    PPValue out;
    out.bits = value;
    out.isUnsigned = true;
    return out;
}

static PPValue pp_value_bool(bool value) {
    return pp_value_signed(value ? 1 : 0);
}

static bool pp_value_truthy(PPValue value) {
    return value.bits != 0;
}

static bool pp_value_use_unsigned(PPValue lhs, PPValue rhs) {
    return lhs.isUnsigned || rhs.isUnsigned;
}

static const Token* parser_peek(PPExprParser* parser) {
    if (!parser || parser->cursor >= parser->count) {
        return NULL;
    }
    return &parser->tokens[parser->cursor];
}

static bool token_is_pp_identifier(const Token* tok) {
    if (!tok || !tok->value) return false;
    if (tok->type == TOKEN_IDENTIFIER) return true;
    return tok->type < TOKEN_IDENTIFIER; // keyword tokens can be macro names in PP context
}

static const Token* parser_advance(PPExprParser* parser) {
    const Token* tok = parser_peek(parser);
    if (tok && tok->type != TOKEN_EOF) {
        parser->cursor++;
    } else if (tok && tok->type == TOKEN_EOF) {
        parser->cursor = parser->count;
    }
    return tok;
}

static bool parser_match(PPExprParser* parser, TokenType type) {
    const Token* tok = parser_peek(parser);
    if (tok && tok->type == type) {
        parser_advance(parser);
        return true;
    }
    return false;
}

static void parser_consume_trailing(PPExprParser* parser) {
    while (parser->cursor < parser->count &&
           parser->tokens[parser->cursor].type == TOKEN_EOF) {
        parser->cursor++;
    }
}

static bool parser_is_done(PPExprParser* parser) {
    parser_consume_trailing(parser);
    return parser->cursor >= parser->count;
}

static PPValue parse_integer_token(const Token* tok, bool* ok) {
    if (!tok || !tok->value) {
        if (ok) *ok = false;
        return pp_value_signed(0);
    }

    bool hasUnsignedSuffix = false;
    const char* suffix = tok->value;
    while (*suffix) {
        if (*suffix == 'u' || *suffix == 'U') {
            hasUnsignedSuffix = true;
        }
        suffix++;
    }

    errno = 0;
    char* end = NULL;
    unsigned long long raw = strtoull(tok->value, &end, 0);
    if (end) {
        while (*end && isalpha((unsigned char)*end)) {
            end++;
        }
    }
    if (errno != 0 || (end && *end != '\0')) {
        if (ok) *ok = false;
        return pp_value_signed(0);
    }
    if (ok) *ok = true;
    if (hasUnsignedSuffix || raw > (unsigned long long)INT64_MAX) {
        return pp_value_unsigned((uint64_t)raw);
    }
    return pp_value_signed((int64_t)raw);
}

static PPValue parse_primary(PPExprParser* parser, bool eval) {
    const Token* tok = parser_peek(parser);
    if (!tok) {
        parser->error = true;
        return pp_value_signed(0);
    }

    if (tok->type == TOKEN_IDENTIFIER && tok->value &&
        strcmp(tok->value, "defined") == 0) {
        parser_advance(parser);
        bool hasParen = parser_match(parser, TOKEN_LPAREN);
        const Token* idTok = parser_peek(parser);
        if (!token_is_pp_identifier(idTok)) {
            parser->error = true;
            return pp_value_signed(0);
        }
        parser_advance(parser);
        if (hasParen && !parser_match(parser, TOKEN_RPAREN)) {
            parser->error = true;
            return pp_value_signed(0);
        }
        if (!eval) {
            return pp_value_signed(0);
        }
        bool isDefined = false;
        if (parser->eval && parser->eval->macros) {
            isDefined = macro_table_lookup(parser->eval->macros, idTok->value) != NULL;
        }
        return pp_value_bool(isDefined);
    }

    switch (tok->type) {
        case TOKEN_NUMBER:
        case TOKEN_CHAR_LITERAL: {
            parser_advance(parser);
            bool ok = false;
            PPValue value = parse_integer_token(tok, &ok);
            if (!ok) {
                parser->error = true;
            }
            return value;
        }
        case TOKEN_IDENTIFIER:
            parser_advance(parser);
            return pp_value_signed(0);
        default:
            parser->error = true;
            return pp_value_signed(0);
    }
}

static int precedence(TokenType op) {
    switch (op) {
        case TOKEN_QUESTION: return 1;
        case TOKEN_LOGICAL_OR: return 2;
        case TOKEN_LOGICAL_AND: return 3;
        case TOKEN_BITWISE_OR: return 4;
        case TOKEN_BITWISE_XOR: return 5;
        case TOKEN_BITWISE_AND: return 6;
        case TOKEN_EQUAL: case TOKEN_NOT_EQUAL: return 7;
        case TOKEN_LESS: case TOKEN_GREATER: case TOKEN_LESS_EQUAL: case TOKEN_GREATER_EQUAL: return 8;
        case TOKEN_LEFT_SHIFT: case TOKEN_RIGHT_SHIFT: return 9;
        case TOKEN_PLUS: case TOKEN_MINUS: return 10;
        case TOKEN_ASTERISK: case TOKEN_DIVIDE: case TOKEN_MODULO: return 11;
        default: return 0;
    }
}

static PPValue binary_value(PPExprParser* parser, TokenType op, PPValue left, PPValue right, bool eval) {
    uint64_t a = left.bits, b = right.bits;
    int64_t x = (int64_t)a, y = (int64_t)b;
    bool u = pp_value_use_unsigned(left, right);
    uint64_t result;
    switch (op) {
        case TOKEN_PLUS: result = a + b; break;
        case TOKEN_MINUS: result = a - b; break;
        case TOKEN_ASTERISK: result = a * b; break;
        case TOKEN_MODULO: case TOKEN_DIVIDE:
            /* An unselected arm still contributes its integer type. */
            if (!eval) return (PPValue){0, u};
            if (!b || (!u && x == INT64_MIN && y == -1)) {
                parser->error = true;
                return pp_value_signed(0);
            }
            if (op == TOKEN_DIVIDE) result = u ? a / b : (uint64_t)(x / y);
            else result = u ? a % b : (uint64_t)(x % y);
            break;
        case TOKEN_LEFT_SHIFT:
        case TOKEN_RIGHT_SHIFT:
            /* Keep the preprocessor's zero result for a negative shift count. */
            if (!right.isUnsigned && y < 0) return (PPValue){0, left.isUnsigned};
            if (op == TOKEN_LEFT_SHIFT) return (PPValue){a << (b & 63u), left.isUnsigned};
            return (PPValue){left.isUnsigned ? a >> (b & 63u) : (uint64_t)(x >> (b & 63u)), left.isUnsigned};
        case TOKEN_LESS: return pp_value_bool(u ? a < b : x < y);
        case TOKEN_LESS_EQUAL: return pp_value_bool(u ? a <= b : x <= y);
        case TOKEN_GREATER: return pp_value_bool(u ? a > b : x > y);
        case TOKEN_GREATER_EQUAL: return pp_value_bool(u ? a >= b : x >= y);
        case TOKEN_EQUAL: return pp_value_bool(a == b);
        case TOKEN_NOT_EQUAL: return pp_value_bool(a != b);
        case TOKEN_BITWISE_AND: result = a & b; break;
        case TOKEN_BITWISE_XOR: result = a ^ b; break;
        case TOKEN_BITWISE_OR: result = a | b; break;
        case TOKEN_LOGICAL_AND: return pp_value_bool(a && b);
        case TOKEN_LOGICAL_OR: return pp_value_bool(a || b);
        default: parser->error = true; return pp_value_signed(0);
    }
    return (PPValue){result, u};
}

typedef enum { START, OPERATORS, PREFIX, GROUP, RIGHT, THEN_ARM, ELSE_ARM } ExprStep;
typedef struct {
    ExprStep step;
    int minimum;
    bool eval;
    bool selectElse;
    TokenType op;
    PPValue left;
} ExprFrame;

/* Precedence climbing with explicit continuations. Only syntactic nesting
 * consumes the public depth allowance. Binary RHS precedence rises strictly
 * between nested groups, so it needs at most eleven extra frames per level. */
static PPValue evaluate(PPExprParser* parser) {
    const size_t maximum = 13u * (FISICS_FRONTEND_MAX_EXPRESSION_DEPTH + 1u);
    size_t capacity = parser->count < maximum ? parser->count + 1u : maximum;
    ExprFrame local[16];
    ExprFrame* frames = capacity <= 16 ? local : malloc(capacity * sizeof(*frames));
    PPValue child = pp_value_signed(0);
    if (!frames) { parser->error = true; return child; }
    size_t used = 1;
    frames[0] = (ExprFrame){.minimum = 1, .eval = true};
    while (used && !parser->error) {
        ExprFrame* f = &frames[used - 1];
        const Token* token = parser_peek(parser);
        TokenType op = token ? token->type : TOKEN_EOF;
        int minimum = 1;
        bool nested = false, eval = f->eval;
        switch (f->step) {
            case START:
                if (op == TOKEN_LPAREN) f->step = GROUP;
                else if (op == TOKEN_MINUS || op == TOKEN_PLUS ||
                         op == TOKEN_LOGICAL_NOT || op == TOKEN_BITWISE_NOT) {
                    f->step = PREFIX;
                    f->op = op;
                    minimum = 12;
                } else {
                    f->left = parse_primary(parser, eval);
                    f->step = OPERATORS;
                    continue;
                }
                nested = true;
                break;
            case OPERATORS: {
                int rank = precedence(op);
                if (rank < f->minimum) {
                    child = f->left;
                    --used;
                    continue;
                }
                f->op = op;
                if (op == TOKEN_QUESTION) {
                    f->step = THEN_ARM;
                    eval = eval && pp_value_truthy(f->left);
                    nested = true;
                } else {
                    f->step = RIGHT;
                    minimum = rank + 1;
                    if (op == TOKEN_LOGICAL_AND) eval = eval && pp_value_truthy(f->left);
                    if (op == TOKEN_LOGICAL_OR) eval = eval && !pp_value_truthy(f->left);
                }
                break;
            }
            case RIGHT:
                f->left = binary_value(parser, f->op, f->left, child, eval);
                f->step = OPERATORS;
                continue;
            case PREFIX:
                --parser->expressionDepth;
                if (eval && f->op == TOKEN_MINUS) child.bits = 0u - child.bits;
                if (eval && f->op == TOKEN_BITWISE_NOT) child.bits = ~child.bits;
                if (f->op == TOKEN_LOGICAL_NOT) child = pp_value_bool(!child.bits);
                f->left = child;
                f->step = OPERATORS;
                continue;
            case GROUP:
                --parser->expressionDepth;
                if (!parser_match(parser, TOKEN_RPAREN)) parser->error = true;
                f->left = child;
                f->step = OPERATORS;
                continue;
            case THEN_ARM:
                if (op != TOKEN_COLON) { parser->error = true; continue; }
                f->selectElse = !pp_value_truthy(f->left);
                eval = eval && f->selectElse;
                f->left = child;
                f->step = ELSE_ARM;
                break; /* Replace the true arm at the same nesting depth. */
            case ELSE_ARM:
                --parser->expressionDepth;
                f->left.isUnsigned = pp_value_use_unsigned(f->left, child);
                if (f->selectElse) f->left.bits = child.bits;
                f->step = OPERATORS;
                continue;
        }
        if (used == capacity || (nested && ++parser->expressionDepth > FISICS_FRONTEND_MAX_EXPRESSION_DEPTH)) {
            parser->error = true;
            break;
        }
        parser_advance(parser);
        frames[used++] = (ExprFrame){.minimum = minimum, .eval = eval};
    }
    if (frames != local) free(frames);
    return child;
}

void pp_expr_evaluator_init(PPExprEvaluator* eval, MacroTable* table) {
    if (!eval) return;
    eval->macros = table;
}

void pp_expr_evaluator_reset(PPExprEvaluator* eval) {
    if (!eval) return;
    eval->macros = NULL;
}

bool pp_expr_eval_tokens(PPExprEvaluator* eval,
                         const Token* tokens,
                         size_t count,
                         uint64_t* outValue) {
    if (!tokens || count == 0) {
        if (outValue) *outValue = 0;
        return false;
    }
    PPExprParser parser;
    parser.eval = eval;
    parser.tokens = tokens;
    parser.count = count;
    parser.cursor = 0;
    parser.expressionDepth = 0;
    parser.error = false;

    PPValue value = evaluate(&parser);
    bool ok = !parser.error;
    ok = ok && parser_is_done(&parser);

    if (ok && outValue) {
        *outValue = value.bits;
    }
    if (!ok && outValue) {
        *outValue = 0;
    }
    return ok;
}

bool pp_expr_eval_range(PPExprEvaluator* eval,
                        const TokenBuffer* buffer,
                        size_t start,
                        size_t end,
                        uint64_t* outValue) {
    if (!buffer || start > buffer->count || start > end || end > buffer->count) {
        if (outValue) *outValue = 0;
        return false;
    }
    size_t length = end - start;
    if (length == 0) {
        if (outValue) *outValue = 0;
        return false;
    }
    return pp_expr_eval_tokens(eval, buffer->tokens + start, length, outValue);
}
