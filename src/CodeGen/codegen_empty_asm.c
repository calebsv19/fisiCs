// SPDX-License-Identifier: Apache-2.0
#include "codegen_private.h"
#include "AST/ast_node.h"
#include <string.h>

/* Only the no-operand compiler barrier subset is represented by this AST.
 * Other assembly forms must fail rather than discard operands or clobbers. */
LLVMValueRef codegenEmptyAsm(CodegenContext* ctx, ASTNode* node) {
    if (!ctx || !node) return NULL;
    if (!node->asmStmt.supportedEmptyAsm) { ctx->hadError = true; return NULL; }
    LLVMTypeRef type = LLVMFunctionType(LLVMVoidTypeInContext(ctx->llvmContext), NULL, 0, 0);
    const char* constraints = node->asmStmt.memoryClobber ? "~{memory}" : "";
    LLVMValueRef assembly = LLVMGetInlineAsm(type, "", 0, constraints, strlen(constraints),
                                           1, 0, LLVMInlineAsmDialectATT, 0);
    return LLVMBuildCall2(ctx->builder, type, assembly, NULL, 0, "");
}
