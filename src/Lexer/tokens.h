// SPDX-License-Identifier: Apache-2.0

#ifndef TOKENS_H
#define TOKENS_H

#include <stdbool.h>
#include "Lexer/source_range.h"
#include "Lexer/token_type.h"

typedef struct Token {
    TokenType type;
    char* value;
    int line;
    int spellingLine;
    int spellingColumn;
    SourceRange location;
    SourceRange macroCallSite;
    SourceRange macroDefinition;
    bool ownsValue; /* True for an owned token spelling, false for a literal or borrowed view. */
    bool hasLeadingSpace; /* Whitespace or a comment before this preprocessing token. */
    bool spellingIsLogical; /* Replacement-list spelling was mapped at definition. */
} Token;

#endif
