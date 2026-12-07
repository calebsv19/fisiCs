// SPDX-License-Identifier: Apache-2.0

#include "token_buffer.h"

#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static const char kTokenBufferUnknownFile[] = "<unknown>";

static const Token* token_buffer_sentinel(void) {
    static bool initialized = false;
    static Token token;
    if (!initialized) {
        memset(&token, 0, sizeof(token));
        token.type = TOKEN_EOF;
        token.value = "EOF";
        token.location.start.file = kTokenBufferUnknownFile;
        token.location.end.file = kTokenBufferUnknownFile;
        initialized = true;
    }
    return &token;
}

void token_buffer_init(TokenBuffer* buffer) {
    if (!buffer) return;
    buffer->tokens = NULL;
    buffer->count = 0;
    buffer->capacity = 0;
}

void token_buffer_destroy(TokenBuffer* buffer) {
    if (!buffer) return;
    for (size_t i = 0; i < buffer->count; ++i) {
        if (buffer->tokens[i].ownsValue) free(buffer->tokens[i].value);
    }
    free(buffer->tokens);
    buffer->tokens = NULL;
    buffer->count = 0;
    buffer->capacity = 0;
}

bool token_buffer_append(TokenBuffer* buffer, Token token) {
    if (!buffer) return false;
    if (buffer->count == buffer->capacity) {
        size_t newCapacity = (buffer->capacity == 0) ? 64 : buffer->capacity * 2;
        Token* newData = (Token*)realloc(buffer->tokens, newCapacity * sizeof(Token));
        if (!newData) {
            return false;
        }
        buffer->tokens = newData;
        buffer->capacity = newCapacity;
    }
    buffer->tokens[buffer->count++] = token;
    return true;
}

const Token* token_buffer_peek(const TokenBuffer* buffer, size_t index) {
    if (!buffer || buffer->count == 0) {
        return token_buffer_sentinel();
    }
    if (index >= buffer->count) {
        return &buffer->tokens[buffer->count - 1];
    }
    return &buffer->tokens[index];
}

bool token_buffer_fill_from_lexer(TokenBuffer* buffer, Lexer* lexer) {
    if (!buffer || !lexer) return false;
    size_t safetyCounter = 0;
    size_t safetyLimit = (lexer->length > 0) ? ((size_t)lexer->length * 4 + 4096) : 4096;
    while (1) {
        Token token = getNextToken(lexer);
        if (!token_buffer_append(buffer, token)) {
            if (token.ownsValue) free(token.value);
            return false;
        }
        if (token.type == TOKEN_EOF) {
            break;
        }
        if (++safetyCounter > safetyLimit) {
            fprintf(stderr, "lexer safety break triggered at position %d\n", lexer->position);
            return false;
        }
    }
    return true;
}
