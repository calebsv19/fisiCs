// SPDX-License-Identifier: Apache-2.0

#include "Parser/Helpers/parser_helpers.h"
#include "Parser/Helpers/parser_lookahead.h"
#include "parser_stmt.h"
#include "parser_main.h"
#include "parser_decl.h"
#include "parser_switch.h"
#include "Parser/Expr/parser_expr.h"
#include "Parser/Expr/parser_expr_pratt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void reportParserDiagAtCurrentToken(Parser* parser, const char* message) {
    if (!parser || parser->suppressErrors || !parser->ctx || !message) {
        return;
    }
    const Token* tok = &parser->currentToken;
    const SourceRange* loc = tok ? &tok->location : NULL;
    if (tok && tok->macroCallSite.start.file) {
        loc = &tok->macroCallSite;
    }
    compiler_report_diag(parser->ctx,
                         loc ? *loc : (SourceRange){0},
                         DIAG_ERROR,
                         CDIAG_PARSER_GENERIC,
                         NULL,
                         "%s",
                         message);
}


ASTNode* handleControlStatements(Parser* parser) {
    // === Type Definitions & Declarations === 
    if (parser->currentToken.type == TOKEN_STRUCT) {
        return handleStructStatements(parser);
    }
    if (parser->currentToken.type == TOKEN_UNION) {
        Parser defProbe = cloneParserWithFreshLexer(parser);
        ParsedType defProbeType = parseType(&defProbe);
        if (defProbeType.inlineStructOrUnionDef &&
            defProbe.currentToken.type == TOKEN_SEMICOLON) {
            parsedTypeFree(&defProbeType);
            freeParserClone(&defProbe);

            ParsedType realType = parseType(parser);
            ASTNode* def = realType.inlineStructOrUnionDef;
            if (!def) {
                parsedTypeFree(&realType);
                printParseError("Invalid union definition", parser);
                return NULL;
            }
            if (parser->currentToken.type != TOKEN_SEMICOLON) {
                parsedTypeFree(&realType);
                printParseError("Expected ';' after union definition", parser);
                return NULL;
            }
            advance(parser); // consume ';'
            parsedTypeFree(&realType);
            return def;
        }
        parsedTypeFree(&defProbeType);
        freeParserClone(&defProbe);
        return handleTypeOrFunctionDeclaration(parser);
    }
    if (parser->currentToken.type == TOKEN_ENUM) {
        Parser defProbe = cloneParserWithFreshLexer(parser);
        ParsedType defProbeType = parseType(&defProbe);
        if (defProbeType.inlineEnumDef &&
            defProbe.currentToken.type == TOKEN_SEMICOLON) {
            parsedTypeFree(&defProbeType);
            freeParserClone(&defProbe);

            ParsedType realType = parseType(parser);
            ASTNode* def = realType.inlineEnumDef;
            if (!def) {
                parsedTypeFree(&realType);
                printParseError("Invalid enum definition", parser);
                return NULL;
            }
            if (parser->currentToken.type != TOKEN_SEMICOLON) {
                parsedTypeFree(&realType);
                printParseError("Expected ';' after enum definition", parser);
                return NULL;
            }
            advance(parser); // consume ';'
            parsedTypeFree(&realType);
            return def;
        }
        parsedTypeFree(&defProbeType);
        freeParserClone(&defProbe);
        return handleTypeOrFunctionDeclaration(parser);
    }
    if (parser->currentToken.type == TOKEN_TYPEDEF)
        return parseTypedef(parser);
    
    // === Loops and tests  ===
    if (parser->currentToken.type == TOKEN_IF)
        return parseIfStatement(parser);
    if (parser->currentToken.type == TOKEN_WHILE)
        return parseWhileLoop(parser);
    if (parser->currentToken.type == TOKEN_DO)
        return parseDoWhileLoop(parser);
    if (parser->currentToken.type == TOKEN_FOR)
        return parseForLoop(parser);
    if (parser->currentToken.type == TOKEN_SWITCH)
        return parseSwitchStatement(parser);
    
    // === Flow Control ===
    if (parser->currentToken.type == TOKEN_GOTO)
        return parseGotoStatement(parser);
    if (parser->currentToken.type == TOKEN_RETURN)
        return parseReturnStatement(parser);
    if (parser->currentToken.type == TOKEN_BREAK)
        return parseBreakStatement(parser);
    if (parser->currentToken.type == TOKEN_CONTINUE)
        return parseContinueStatement(parser);
    if (parser->currentToken.type == TOKEN_ASM) {
        return parseAsmStatement(parser);
    }
     
     
    return NULL; // No matching control keyword
}




ASTNode* parseAssignment(Parser* parser) {
    // Ensure we are assigning to a valid identifier
    if (parser->currentToken.type != TOKEN_IDENTIFIER) {
        printf("Error: expected variable name at line %d\n", parser->currentToken.line);
        return NULL;
    }
    
    ASTNode* idNode = createIdentifierNode(parser->currentToken.value);
    astNodeSetProvenance(idNode, &parser->currentToken);
    advance(parser); // Consume identifier
    
    // Handle assignment operators: '=', '+=', '-=', '*=', '/=', '%=', '&=', '|=', '^=', '<<=', '>>='
    TokenType assignOp = parser->currentToken.type;
    if (assignOp == TOKEN_ASSIGN || assignOp == TOKEN_PLUS_ASSIGN ||
        assignOp == TOKEN_MINUS_ASSIGN || assignOp == TOKEN_MULT_ASSIGN ||
        assignOp == TOKEN_DIV_ASSIGN || assignOp == TOKEN_MOD_ASSIGN ||
        assignOp == TOKEN_BITWISE_AND_ASSIGN || assignOp == TOKEN_BITWISE_OR_ASSIGN ||
        assignOp == TOKEN_BITWISE_XOR_ASSIGN || assignOp == TOKEN_LEFT_SHIFT_ASSIGN ||
        assignOp == TOKEN_RIGHT_SHIFT_ASSIGN) {
     
        advance(parser); // Consume assignment operator
    } else {
        printf("Error: expected assignment operator at line %d\n", parser->currentToken.line);
        return NULL;
    }
    
    ASTNode* expr = parseExpression(parser);
             
    if (parser->currentToken.type != TOKEN_SEMICOLON) {
        printf("Error: expected ';' at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume ';'
            
    return createAssignmentNode(idNode, expr, assignOp);
}


// tests and loops
ASTNode* parseIfStatement(Parser* parser) {
    if (parser->currentToken.type != TOKEN_IF) {
        printf("Error: expected 'if' at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume 'if'
         
    if (parser->currentToken.type != TOKEN_LPAREN) {
        reportParserDiagAtCurrentToken(parser, "expected '(' after 'if'");
        printf("Error: expected '(' after 'if' at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume '('
        
    ASTNode* condition = parseBooleanExpression(parser);
 
    if (parser->currentToken.type != TOKEN_RPAREN) {
        printf("Error: expected ')' after condition at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume ')'
        
    ASTNode* thenBody = NULL;
    if (parser->currentToken.type == TOKEN_LBRACE) {
        thenBody = parseBlock(parser);
    } else {
        thenBody = parseStatement(parser);
    }
     
    if (!thenBody) {
        printf("Error: Invalid body in 'if' statement at line %d\n", parser->currentToken.line);
        return NULL;
    }
        
    ASTNode* elseBody = NULL;
    if (parser->currentToken.type == TOKEN_ELSE) {
        advance(parser); // Consume 'else'
        if (parser->currentToken.type == TOKEN_IF) {
            // Handle 'else if' as an embedded if statement
            elseBody = parseIfStatement(parser);
        } else {
            elseBody = (parser->currentToken.type == TOKEN_LBRACE) ? parseBlock(parser) :
                                parseStatement(parser);
        }
    
        if (!elseBody) {
            printf("Error: Invalid body in 'else' statement at line %d\n", 
				parser->currentToken.line);
            return NULL;
        }
    }
    
    if (elseBody) {
        return createIfElseStatementNode(condition, thenBody, elseBody);
    } else {
        return createIfStatementNode(condition, thenBody);
    }   
}

ASTNode* parseWhileLoop(Parser* parser) {
    if (parser->currentToken.type != TOKEN_WHILE) {
        printf("Error: expected 'while' at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume 'while'
    
    if (parser->currentToken.type != TOKEN_LPAREN) {
        reportParserDiagAtCurrentToken(parser, "expected '(' after 'while'");
        printf("Error: expected '(' after 'while' at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume '('
    
    size_t errorsBefore = compiler_diagnostics_parser_error_count(parser->ctx);
    ASTNode* condition = parseBooleanExpression(parser);
    if (!condition) {
        if (compiler_diagnostics_parser_error_count(parser->ctx) == errorsBefore) {
            printParseError("invalid while condition", parser);
        }
        /* Consume the malformed loop as one statement. The next declaration
         * must still be visible to recovery and subsequent semantic checks. */
        if (parser->currentToken.type != TOKEN_RPAREN) {
            return NULL;
        }
    }
     
    if (parser->currentToken.type != TOKEN_RPAREN) {
        printf("Error: expected ')' after while condition at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume ')'
    
    // Parse loop body: Prefer `{}` blocks but allow single statements
    ASTNode* body;
    if (parser->currentToken.type == TOKEN_LBRACE) {
        body = parseBlock(parser); // Parse full block `{ ... }`
    } else {
        body = parseStatement(parser); // Parse single statement
    }
     
    if (!body) {
        printf("Error: Invalid body in 'while' loop at line %d\n", parser->currentToken.line);
        return NULL;
    }
     
    return createWhileLoopNode(condition, body, false);
}

ASTNode* parseDoWhileLoop(Parser* parser) {
    if (parser->currentToken.type != TOKEN_DO) {
        printf("Error: expected 'do' at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume 'do'
    
    // Parse loop body: Prefer `{}` blocks but allow single statements
    ASTNode* body;
    if (parser->currentToken.type == TOKEN_LBRACE) {
        body = parseBlock(parser); // Parse full block `{ ... }`
    } else {
        body = parseStatement(parser); // Parse single statement
    }
     
    if (!body) {
        reportParserDiagAtCurrentToken(parser, "invalid body in 'do-while' loop");
        printf("Error: Invalid body in 'do-while' loop at line %d\n", parser->currentToken.line);
        return NULL;
    }
     
    // Ensure 'while' follows
    if (parser->currentToken.type != TOKEN_WHILE) {
        reportParserDiagAtCurrentToken(parser, "expected 'while' after 'do' block");
        printf("Error: expected 'while' after 'do' block at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume 'while'
    
    // Ensure '(' follows 'while'
    if (parser->currentToken.type != TOKEN_LPAREN) {
        reportParserDiagAtCurrentToken(parser, "expected '(' after 'while'");
        printf("Error: expected '(' after 'while' at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume '('
    
    // Parse loop condition
    ASTNode* condition = parseBooleanExpression(parser);
    if (!condition) {
        printf("Error: Invalid condition in 'do-while' loop at line %d\n", 
				parser->currentToken.line);
        return NULL;
    }
     
    // Ensure ')' follows condition
    if (parser->currentToken.type != TOKEN_RPAREN) {
        reportParserDiagAtCurrentToken(parser, "expected ')' after condition");
        printf("Error: expected ')' after condition at line %d\n", 
			parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume ')'
    
    // Ensure ';' follows ')'
    if (parser->currentToken.type != TOKEN_SEMICOLON) {
        reportParserDiagAtCurrentToken(parser, "expected ';' after 'do-while' statement");
        printf("Error: expected ';' after 'do-while' statement at line %d\n", 
			parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume ';'
    
    return createWhileLoopNode(condition, body, true); // `true` indicates a `do-while` loop
}

ASTNode* parseForLoop(Parser* parser) {
    PARSER_DEBUG_PRINTF("DEBUG: Entering parseForLoop() at line %d\n", parser->currentToken.line);
 
    if (parser->currentToken.type != TOKEN_FOR) {
        printf("Error: expected 'for' at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume 'for'
     
    if (parser->currentToken.type != TOKEN_LPAREN) {   
        reportParserDiagAtCurrentToken(parser, "expected '(' after 'for'");
        printf("Error: expected '(' after 'for' at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume '('
            
    // Parse for-loop components using helper methods
    ASTNode* init = parseForLoopInitializer(parser);
    ASTNode* condition = parseForLoopCondition(parser);
    ASTNode* increment = parseForLoopIncrement(parser);
            
    if (parser->currentToken.type != TOKEN_RPAREN) {
        printf("Error: expected ')' after for-loop increment at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume ')'
    
    ASTNode* body = NULL;
        
    if (parser->currentToken.type == TOKEN_LBRACE) {
        body = parseBlock(parser);  // true `{ ... }` block
    } else {
        // Single statement — wrap it in a block manually
        ASTNode* single = parseStatement(parser);
        if (!single) {
            printf("Error: Invalid statement in 'for' loop at line %d\n", parser->currentToken.line);
            return NULL;
        }
        ASTNode** stmts = malloc(sizeof(ASTNode*));
        stmts[0] = single;
        body = createBlockNode(stmts, 1);
    }
            
    return createForLoopNode(init, condition, increment, body);
}


ASTNode* parseForLoopInitializer(Parser* parser) {
    PARSER_DEBUG_PRINTF("DEBUG: Parsing for-loop initializer at line %d\n", parser->currentToken.line);
    ASTNode* init = NULL;
    
    if (parser->currentToken.type != TOKEN_SEMICOLON) {
        if (parserLooksLikeTypeDeclarationAt(parser, PARSER_TYPE_DECL_SITE_FOR_INIT)) {
            init = parseDeclarationForLoop(parser);
        } else {
            init = parseCommaExpression(parser);  // Allow comma operator in init clause
        }
         
        if (!init) {
            printf("Error: Invalid initializer in for-loop at line %d\n", parser->currentToken.line);
            return NULL;
        }
    }
     
    if (parser->currentToken.type != TOKEN_SEMICOLON) {
        reportParserDiagAtCurrentToken(parser, "expected ';' after for-loop initializer");
        printf("Error: expected ';' after for-loop initializer at line %d\n", 
				parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume ';'
    return init;
}

ASTNode* parseForLoopCondition(Parser* parser) {
    PARSER_DEBUG_PRINTF("DEBUG: Parsing for-loop condition at line %d\n", parser->currentToken.line);
    ASTNode* condition = NULL;
    
    if (parser->currentToken.type != TOKEN_SEMICOLON) {
        size_t errorsBefore = compiler_diagnostics_parser_error_count(parser->ctx);
        condition = parseExpression(parser);
        if (!condition) {
            if (compiler_diagnostics_parser_error_count(parser->ctx) == errorsBefore) {
                printParseError("invalid for-loop condition", parser);
            }
            /* Only an omitted condition denotes an unconditional loop. */
            if (parser->currentToken.type == TOKEN_SEMICOLON) {
                condition = createNumberLiteralNode("0");
            }
        }
    }
     
    if (parser->currentToken.type != TOKEN_SEMICOLON) {
        reportParserDiagAtCurrentToken(parser, "expected ';' after for-loop condition");
        printf("Error: expected ';' after for-loop condition at line %d\n", 
			parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume ';'
    return condition;
}
 
 
ASTNode* parseForLoopIncrement(Parser* parser) {
    PARSER_DEBUG_PRINTF("DEBUG: Parsing for-loop increment at line %d\n", parser->currentToken.line);
    
    ASTNode* increment = NULL;
    
    //  Allow prefix or postfix forms and compound expressions
    if (parser->currentToken.type != TOKEN_RPAREN) {
        increment = parseCommaExpression(parser);  // Full expression parsing
        if (!increment) {
            printf("Error: Invalid increment in for-loop at line %d\n", parser->currentToken.line);
            return NULL;
        }
    }
     
    return increment;
}





// jump locations
ASTNode* parseReturnStatement(Parser* parser) {
    if (parser->currentToken.type != TOKEN_RETURN) {
        printf("Error: expected 'return' at line %d\n", parser->currentToken.line);
        return NULL;
    }
    Token returnTok = parser->currentToken;
    advance(parser); // Consume 'return'

    ASTNode* expr = NULL;

    // If not a semicolon, parse a return expression
    if (parser->currentToken.type != TOKEN_SEMICOLON) {
        if (parser->mode == PARSER_MODE_PRATT) {
            expr = parseExpressionPratt(parser, -1);  // Loosest floor at statement scope
            PARSER_DEBUG_PRINTF("DEBUG: Parsed return expr (PRATT, rbp=-1)\n");
        } else {
            expr = parseExpression(parser);
            PARSER_DEBUG_PRINTF("DEBUG: Parsed return expr (RECURSIVE)\n");
        }

        if (!expr) {
            printf("Error: Invalid return expression at line %d\n", parser->currentToken.line);
            return NULL;
        }
    }

    if (parser->currentToken.type != TOKEN_SEMICOLON) {
        reportParserDiagAtCurrentToken(parser, "expected ';' after return statement");
        printf("Error: expected ';' after return statement at line %d\n", parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume ';'

    ASTNode* ret = createReturnNode(expr);
    if (ret && !expr) {
        astNodeSetProvenance(ret, &returnTok);
    }
    return ret;
}


ASTNode* parseBreakStatement(Parser* parser) {
    if (parser->currentToken.type != TOKEN_BREAK) {
        printf("Error: expected 'break' at line %d\n", parser->currentToken.line);
        return NULL;
    }
    Token breakTok = parser->currentToken;
    advance(parser); // Consume 'break'
    
    if (parser->currentToken.type != TOKEN_SEMICOLON) {
        printf("Error: expected ';' after 'break' statement at line %d\n", 
			parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume ';'
    ASTNode* node = createBreakNode();
    if (node) {
        astNodeSetProvenance(node, &breakTok);
    }
    return node;
}
        
ASTNode* parseContinueStatement(Parser* parser) {
    if (parser->currentToken.type != TOKEN_CONTINUE) {
        printf("Error: expected 'continue' at line %d\n", parser->currentToken.line);
        return NULL;
    }
    Token continueTok = parser->currentToken;
    advance(parser); // Consume 'continue'
            
    if (parser->currentToken.type != TOKEN_SEMICOLON) {
        printf("Error: expected ';' after 'continue' statement at line %d\n",
		 parser->currentToken.line);
        return NULL;
    }
    advance(parser); // Consume ';'
    ASTNode* node = createContinueNode();
    if (node) {
        astNodeSetProvenance(node, &continueTok);
    }
    return node;
}

ASTNode* parseGotoStatement(Parser* parser) {
    if (parser->currentToken.type != TOKEN_GOTO) {
        printParseError("Expected 'goto'", parser);
        return NULL;
    }
    Token gotoTok = parser->currentToken;
    advance(parser); // consume 'goto'
    
    if (parser->currentToken.type != TOKEN_IDENTIFIER) {
        printParseError("Expected label name after 'goto'", parser);
        return NULL;
    }
     
    char* label = parser->currentToken.value;
    advance(parser); // consume label
    
    if (parser->currentToken.type != TOKEN_SEMICOLON) {
        printParseError("Expected ';' after label in goto statement", parser);
        return NULL;
    }
    advance(parser); // consume ';'
    
    ASTNode* node = createGotoStatementNode(label);
    if (node) {
        astNodeSetProvenance(node, &gotoTok);
    }
    return node;
}

ASTNode* parseLabel(Parser* parser) {
    if (parser->currentToken.type == TOKEN_IDENTIFIER) {
        Token next = peekNextToken(parser);
        if (next.type == TOKEN_COLON) {
            const char* labelName = parser->currentToken.value;
            Token labelTok = parser->currentToken;
            
            advance(parser);  // consume identifier
            advance(parser);  // consume colon
            
            ASTNode* statement = parseStatement(parser);
            ASTNode* node = createLabelDeclarationNode(labelName, statement);
            if (node) {
                astNodeSetProvenance(node, &labelTok);
            }
            return node;
        }
    }
    return NULL;
}



ASTNode* parseAsmStatement(Parser* parser) {
    advance(parser); // consume 'asm'

    while (parser->currentToken.type == TOKEN_VOLATILE ||
           parser->currentToken.type == TOKEN_INLINE ||
           (parser->currentToken.type == TOKEN_IDENTIFIER && parser->currentToken.value &&
            (strcmp(parser->currentToken.value, "__volatile__") == 0 ||
             strcmp(parser->currentToken.value, "__volatile") == 0))) {
        advance(parser);
    }

    unsigned bodyTokens = 0;
    bool emptyBarrier = true;
    char* asmText = NULL;
    if (parser->currentToken.type == TOKEN_LPAREN) {
        int depth = 0;
        while (parser->currentToken.type != TOKEN_EOF) {
            if (parser->currentToken.type == TOKEN_LPAREN) {
                depth++;
            } else if (parser->currentToken.type == TOKEN_RPAREN) {
                depth--;
                if (depth == 0) {
                    advance(parser);
                    break;
                }
            } else if (!asmText && parser->currentToken.type == TOKEN_STRING) {
                asmText = strdup(parser->currentToken.value);
            }
            if (!(depth == 1 && parser->currentToken.type == TOKEN_LPAREN && bodyTokens == 0)) {
                const Token* token = &parser->currentToken;
                bool matches = (bodyTokens == 0 && token->type == TOKEN_STRING && token->value && token->value[0] == '\0') ||
                    (bodyTokens >= 1 && bodyTokens <= 3 && token->type == TOKEN_COLON) ||
                    (bodyTokens == 4 && token->type == TOKEN_STRING && token->value && strcmp(token->value, "memory") == 0);
                emptyBarrier = emptyBarrier && matches;
                ++bodyTokens;
            }
            advance(parser);
        }
    } else if (parser->currentToken.type == TOKEN_STRING) {
        asmText = strdup(parser->currentToken.value);
        advance(parser);
    } else {
        printParseError("Expected asm(\"...\") or string literal after 'asm'", parser);
        return NULL;
    }

    if (parser->currentToken.type != TOKEN_SEMICOLON) {
        printParseError("Expected ';' after asm statement", parser);
        free(asmText);
        return NULL;
    }
    advance(parser);

    ASTNode* node = createAsmNode(asmText);
    if (node) {
        node->asmStmt.supportedEmptyAsm = emptyBarrier && (bodyTokens == 1 || bodyTokens == 5);
        node->asmStmt.memoryClobber = node->asmStmt.supportedEmptyAsm && bodyTokens == 5;
    }
    return node;
}

static bool currentTokenStartsDeclaration(Parser* parser) {
    if (parser->currentToken.type == TOKEN_TYPEDEF) {
        return true;
    }
    return parserLooksLikeTypeDeclarationAt(parser, PARSER_TYPE_DECL_SITE_SYNC_RECOVERY);
}

void parserSyncToStatementEnd(Parser* parser) {
    if (!parser) return;
    int depth = 0;
    while (parser->currentToken.type != TOKEN_EOF) {
        if (parser->currentToken.type == TOKEN_LBRACE) {
            depth++;
            advance(parser);
            continue;
        }
        if (parser->currentToken.type == TOKEN_RBRACE) {
            if (depth == 0) {
                break;
            }
            depth--;
            advance(parser);
            continue;
        }
        if (parser->currentToken.type == TOKEN_SEMICOLON && depth == 0) {
            advance(parser);
            break;
        }
        advance(parser);
    }
}

void parserSyncToDeclarationStart(Parser* parser) {
    if (!parser) return;
    while (parser->currentToken.type != TOKEN_EOF) {
        if (parser->currentToken.type == TOKEN_SEMICOLON) {
            advance(parser);
            break;
        }
        if (parser->currentToken.type == TOKEN_RBRACE) {
            break;
        }
        if (currentTokenStartsDeclaration(parser)) {
            break;
        }
        advance(parser);
    }
}
