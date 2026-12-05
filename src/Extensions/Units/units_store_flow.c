// SPDX-License-Identifier: Apache-2.0
#include "Extensions/Units/units_store_flow.h"
#include "Extensions/extension_units_expr_bindings.h"
#include "Syntax/const_eval.h"
#include "Parser/Helpers/designated_init.h"

#include <string.h>

/* Supplemental must-analysis for an unescaped automatic pointer. Unhandled
 * syntax or exhausted budgets yield unknown. No diagnostics during replay. */
enum { MAX_EDGES = 256, MAX_PENDING = 64, MAX_STEPS = 1024 };
typedef enum { EFFECT, TEST, EITHER, LABEL, JUMP, COUNTER } Op;
typedef struct {
    Op op;
    ASTNode* ast;
    int next, alternative;
} Edge;
typedef struct {
    Edge edges[MAX_EDGES];
    int used;
    bool unsupported;
} Graph;
typedef struct {
    int pc;
    const FisicsUnitsAnnotation* target;
    const ASTNode* counter;
    int value;
} Path;

static bool op_is(const char* actual, const char* expected) {
    return actual && !strcmp(actual, expected);
}

static bool pure(ASTNode* n) {
    if (!n)
        return true;
    switch (n->type) {
    case AST_IDENTIFIER:
    case AST_NUMBER_LITERAL:
    case AST_STRING_LITERAL:
    case AST_CHAR_LITERAL:
        return true;
    case AST_ARRAY_ACCESS:
        return pure(n->arrayAccess.array) && pure(n->arrayAccess.index);
    case AST_POINTER_DEREFERENCE:
        return pure(n->pointerDeref.pointer);
    case AST_UNARY_EXPRESSION:
        return !op_is(n->expr.op, "++") && !op_is(n->expr.op, "--") && pure(n->expr.left);
    case AST_BINARY_EXPRESSION:
        return pure(n->expr.left) && pure(n->expr.right);
    default:
        return false;
    }
}

static bool supported_effect(ASTNode* n) {
    if (pure(n))
        return true;
    switch (n->type) {
    case AST_ASSIGNMENT:
        return pure(n->assignment.target) && pure(n->assignment.value);
    case AST_UNARY_EXPRESSION:
        return pure(n->expr.left);
    case AST_FUNCTION_CALL:
        if (!pure(n->functionCall.callee))
            return false;
        for (size_t i = 0; i < n->functionCall.argumentCount; ++i)
            if (!pure(n->functionCall.arguments[i]))
                return false;
        return true;
    case AST_VARIABLE_DECLARATION:
        for (size_t i = 0; i < n->varDecl.varCount; ++i) {
            const ParsedType* t = astVarDeclTypeAt(n, i);
            if (!t || t->kind != TYPE_PRIMITIVE || t->isStatic || t->isExtern ||
                t->inlineStructOrUnionDef || t->inlineEnumDef)
                return false;
            for (size_t j = 0; j < t->derivationCount; ++j)
                if (parsedTypeGetDerivation(t, j)->kind != TYPE_DERIVATION_POINTER)
                    return false;
            DesignatedInit* init = n->varDecl.initializers ? n->varDecl.initializers[i] : NULL;
            if (init && (init->indexExpr || !pure(init->expression)))
                return false;
        }
        return !n->varDecl.arraySize && !n->varDecl.bitFieldWidth;
    default:
        return false;
    }
}

static int edge(Graph* g, Op op, ASTNode* n, int next, int alternative) {
    if (g->used + 1 >= MAX_EDGES) {
        g->unsupported = true;
        return 0;
    }
    int id = ++g->used;
    g->edges[id] = (Edge){op, n, next, alternative};
    return id;
}

static int lower(Graph* g, ASTNode* n, int next, int on_break, int on_continue) {
    if (!n || g->unsupported)
        return next;
    switch (n->type) {
    case AST_BLOCK:
        for (size_t i = n->block.statementCount; i; --i)
            next = lower(g, n->block.statements[i - 1], next, on_break, on_continue);
        return next;
    case AST_IF_STATEMENT: {
        if (!pure(n->ifStmt.condition))
            break;
        int yes = lower(g, n->ifStmt.thenBranch, next, on_break, on_continue);
        int no = lower(g, n->ifStmt.elseBranch, next, on_break, on_continue);
        return edge(g, TEST, n->ifStmt.condition, yes, no);
    }
    case AST_FOR_LOOP:
    case AST_WHILE_LOOP: {
        bool counted = n->type == AST_FOR_LOOP;
        ASTNode* condition = counted ? n->forLoop.condition : n->whileLoop.condition;
        if (!pure(condition))
            break;
        int test = edge(g, TEST, condition, 0, next);
        int step = counted ? lower(g, n->forLoop.increment, test, next, test) : test;
        int body = lower(g, counted ? n->forLoop.body : n->whileLoop.body, step, next, step);
        g->edges[test].next = body;
        if (!counted)
            return n->whileLoop.isDoWhile ? body : test;
        ASTNode* init = n->forLoop.initializer;
        if (!supported_effect(init))
            break;
        return edge(g, COUNTER, init, test, 0);
    }
    case AST_SWITCH: {
        if (!pure(n->switchStmt.condition))
            break;
        int fall = next, dispatch = 0;
        bool exhaustive = false;
        for (size_t i = n->switchStmt.caseListSize; i; --i) {
            ASTNode* c = n->switchStmt.caseList[i - 1];
            if (!c || c->type != AST_CASE || c->caseStmt.nextCase || !pure(c->caseStmt.caseValue))
                goto unsupported;
            for (size_t j = c->caseStmt.caseBodySize; j; --j)
                fall = lower(g, c->caseStmt.caseBody[j - 1], fall, next, on_continue);
            dispatch = i == n->switchStmt.caseListSize ? fall : edge(g, EITHER, NULL, fall, dispatch);
            exhaustive |= c->caseStmt.caseValue == NULL;
        }
        return exhaustive ? dispatch : edge(g, EITHER, NULL, next, dispatch);
    }
    case AST_LABEL_DECLARATION: {
        int body = lower(g, n->label.statement, next, on_break, on_continue);
        return edge(g, LABEL, n, body, 0);
    }
    case AST_GOTO_STATEMENT:
        return edge(g, JUMP, n, 0, 0);
    case AST_BREAK:
        return on_break;
    case AST_CONTINUE:
        return on_continue;
    case AST_RETURN:
        if (pure(n->returnStmt.returnValue))
            return 0;
        break;
    default:
        if (supported_effect(n))
            return edge(g, EFFECT, n, next, 0);
    }
unsupported:
    g->unsupported = true;
    return 0;
}

static int small_value(struct CompilerContext* ctx, struct Scope* scope, Path p, ASTNode* n) {
    if (n && n->type == AST_IDENTIFIER && p.counter && fisics_units_lookup_origin(ctx, n) == p.counter)
        return p.value;
    long long value;
    if (n && n->type == AST_NUMBER_LITERAL && constEvalInteger(n, scope, &value, false) && value >= 0 &&
        value <= 127)
        return (int)value;
    return -1;
}

static int condition(struct CompilerContext* ctx, struct Scope* scope, Path p, ASTNode* n) {
    if (!n)
        return 1;
    if (n->type == AST_UNARY_EXPRESSION && op_is(n->expr.op, "!")) {
        int v = small_value(ctx, scope, p, n->expr.left);
        return v < 0 ? -1 : !v;
    }
    if (n->type != AST_BINARY_EXPRESSION)
        return small_value(ctx, scope, p, n);
    int a = small_value(ctx, scope, p, n->expr.left), b = small_value(ctx, scope, p, n->expr.right);
    if (a < 0 || b < 0)
        return -1;
    if (op_is(n->expr.op, "=="))
        return a == b;
    if (op_is(n->expr.op, "!="))
        return a != b;
    if (op_is(n->expr.op, "<"))
        return a < b;
    if (op_is(n->expr.op, "<="))
        return a <= b;
    if (op_is(n->expr.op, ">"))
        return a > b;
    if (op_is(n->expr.op, ">="))
        return a >= b;
    return -1;
}

static const FisicsUnitsAnnotation* address_unit(struct CompilerContext* ctx, ASTNode* n) {
    if (!n || n->type != AST_UNARY_EXPRESSION || !op_is(n->expr.op, "&") || !n->expr.left ||
        n->expr.left->type != AST_IDENTIFIER)
        return NULL;
    return fisics_extension_lookup_units_annotation_binding(ctx, n->expr.left);
}

static void transfer(struct CompilerContext* ctx, struct Scope* scope, const ASTNode* pointer, Edge e,
                     Path* p) {
    ASTNode* n = e.ast;
    if (!n)
        return;
    if (n->type == AST_VARIABLE_DECLARATION) {
        for (size_t i = 0; i < n->varDecl.varCount; ++i) {
            ASTNode* name = n->varDecl.varNames[i];
            DesignatedInit* init = n->varDecl.initializers ? n->varDecl.initializers[i] : NULL;
            ASTNode* value = init ? init->expression : NULL;
            if (name == pointer)
                p->target = address_unit(ctx, value);
            const ParsedType* t = astVarDeclTypeAt(n, i);
            if (e.op == COUNTER && t->primitiveType == TOKEN_INT && !t->pointerDepth &&
                !t->derivationCount && !t->isVolatile && !t->isComplex && !t->isImaginary) {
                p->value = small_value(ctx, scope, *p, value);
                p->counter = name;
            }
        }
    } else if (n->type == AST_ASSIGNMENT || (n->type == AST_UNARY_EXPRESSION &&
                                             (op_is(n->expr.op, "++") || op_is(n->expr.op, "--")))) {
        bool assign = n->type == AST_ASSIGNMENT;
        ASTNode* lhs = assign ? n->assignment.target : n->expr.left;
        const ASTNode* origin = fisics_units_lookup_origin(ctx, lhs);
        if (!lhs || lhs->type != AST_IDENTIFIER || !origin) {
            p->counter = NULL;
            p->target = NULL;
        } else {
            if (origin == pointer)
                p->target = assign && op_is(n->assignment.op, "=")
                                ? address_unit(ctx, n->assignment.value)
                                : NULL;
            if (origin == p->counter) {
                if (!assign && p->value >= 0 && p->value < 127)
                    p->value += op_is(n->expr.op, "++") ? 1 : -1;
                else
                    p->counter = NULL;
            }
        }
    } else if (n->type == AST_FUNCTION_CALL) {
        p->counter = NULL;
        p->target = NULL;
    }
}

const FisicsUnitsAnnotation* fisics_units_store_flow(struct CompilerContext* ctx, struct Scope* scope,
                                                     ASTNode* body, const ASTNode* store,
                                                     const ASTNode* pointer) {
    Graph g = {0};
    int start = lower(&g, body, 0, 0, 0);
    if (g.unsupported)
        return NULL;
    for (int i = 1; i <= g.used; ++i) {
        Edge* e = &g.edges[i];
        if (e->op != JUMP)
            continue;
        for (int j = 1; j <= g.used; ++j)
            if (g.edges[j].op == LABEL && op_is(e->ast->gotoStmt.label, g.edges[j].ast->label.labelName))
                e->next = j;
        if (!e->next)
            return NULL;
    }
    Path pending[MAX_PENDING] = {{.pc = start}};
    int count = 1, steps = 0;
    const FisicsUnitsAnnotation* common = NULL;
    while (count) {
        Path p = pending[--count];
        while (p.pc) {
            if (++steps > MAX_STEPS)
                return NULL;
            Edge e = g.edges[p.pc];
            if (e.ast == store) {
                if (!p.target || !p.target->unitResolved || !p.target->resolved ||
                    p.target->dimDuplicateCount > 1 || !p.target->unitDef ||
                    (common && common != p.target))
                    return NULL;
                common = p.target;
            }
            p.pc = e.next;
            if (e.op == TEST || e.op == EITHER) {
                int v = e.op == EITHER ? -1 : condition(ctx, scope, p, e.ast);
                if (v == 0)
                    p.pc = e.alternative;
                if (v < 0) {
                    if (count == MAX_PENDING)
                        return NULL;
                    pending[count] = p;
                    pending[count++].pc = e.alternative;
                }
            } else if (e.op == EFFECT || e.op == COUNTER)
                transfer(ctx, scope, pointer, e, &p);
        }
    }
    return common;
}
