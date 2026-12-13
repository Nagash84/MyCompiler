#include "ast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *ast_strdup_slice(const char *start, int length) {
    if (length < 0) length = 0;
    char *copy = malloc((size_t)length + 1);
    if (copy == NULL) return NULL;
    if (length > 0) {
        memcpy(copy, start, (size_t)length);
    }
    copy[length] = '\0';
    return copy;
}

static Expr *alloc_expr(ExprKind kind, int line, int column) {
    Expr *expr = malloc(sizeof(*expr));
    if (expr == NULL) return NULL;
    expr->kind = kind;
    expr->line = line;
    expr->column = column;
    return expr;
}

static Stmt *alloc_stmt(StmtKind kind, int line, int column) {
    Stmt *stmt = malloc(sizeof(*stmt));
    if (stmt == NULL) return NULL;
    stmt->kind = kind;
    stmt->line = line;
    stmt->column = column;
    return stmt;
}

Expr *ast_expr_int(long long value, int line, int column) {
    Expr *e = alloc_expr(EXPR_INT, line, column);
    if (e != NULL) e->as.int_lit.value = value;
    return e;
}

Expr *ast_expr_float(double value, int line, int column) {
    Expr *e = alloc_expr(EXPR_FLOAT, line, column);
    if (e != NULL) e->as.float_lit.value = value;
    return e;
}

Expr *ast_expr_string(char *value, int line, int column) {
    Expr *e = alloc_expr(EXPR_STRING, line, column);
    if (e == NULL) {
        free(value);
        return NULL;
    }
    e->as.string_lit.value = value;
    return e;
}

Expr *ast_expr_bool(int value, int line, int column) {
    Expr *e = alloc_expr(EXPR_BOOL, line, column);
    if (e != NULL) e->as.bool_lit.value = value ? 1 : 0;
    return e;
}

Expr *ast_expr_ident(char *name, int line, int column) {
    Expr *e = alloc_expr(EXPR_IDENT, line, column);
    if (e == NULL) {
        free(name);
        return NULL;
    }
    e->as.ident.name = name;
    return e;
}

Expr *ast_expr_unary(TokenType op, Expr *operand, int line, int column) {
    Expr *e = alloc_expr(EXPR_UNARY, line, column);
    if (e == NULL) {
        ast_expr_free(operand);
        return NULL;
    }
    e->as.unary.op = op;
    e->as.unary.operand = operand;
    return e;
}

Expr *ast_expr_binary(TokenType op, Expr *left, Expr *right, int line, int column) {
    Expr *e = alloc_expr(EXPR_BINARY, line, column);
    if (e == NULL) {
        ast_expr_free(left);
        ast_expr_free(right);
        return NULL;
    }
    e->as.binary.op = op;
    e->as.binary.left = left;
    e->as.binary.right = right;
    return e;
}

Expr *ast_expr_pipe(Expr *left, Expr *right, int line, int column) {
    Expr *e = alloc_expr(EXPR_PIPE, line, column);
    if (e == NULL) {
        ast_expr_free(left);
        ast_expr_free(right);
        return NULL;
    }
    e->as.pipe.left = left;
    e->as.pipe.right = right;
    return e;
}

Expr *ast_expr_assign(char *name, Expr *value, int line, int column) {
    Expr *e = alloc_expr(EXPR_ASSIGN, line, column);
    if (e == NULL) {
        free(name);
        ast_expr_free(value);
        return NULL;
    }
    e->as.assign.name = name;
    e->as.assign.value = value;
    return e;
}

Expr *ast_expr_call(Expr *callee, Expr **args, size_t arg_count, int line, int column) {
    Expr *e = alloc_expr(EXPR_CALL, line, column);
    if (e == NULL) {
        ast_expr_free(callee);
        for (size_t i = 0; i < arg_count; i++) {
            ast_expr_free(args[i]);
        }
        free(args);
        return NULL;
    }
    e->as.call.callee = callee;
    e->as.call.args = args;
    e->as.call.arg_count = arg_count;
    return e;
}

Stmt *ast_stmt_let(char *name, char *type_name, Expr *initializer, int line, int column) {
    Stmt *s = alloc_stmt(STMT_LET, line, column);
    if (s == NULL) {
        free(name);
        free(type_name);
        ast_expr_free(initializer);
        return NULL;
    }
    s->as.let_stmt.name = name;
    s->as.let_stmt.type_name = type_name;
    s->as.let_stmt.initializer = initializer;
    return s;
}

Stmt *ast_stmt_fn(char *name, Param *params, size_t param_count, char *return_type,
                  Stmt *body, int line, int column) {
    Stmt *s = alloc_stmt(STMT_FN, line, column);
    if (s == NULL) {
        free(name);
        for (size_t i = 0; i < param_count; i++) {
            free(params[i].name);
            free(params[i].type_name);
        }
        free(params);
        free(return_type);
        ast_stmt_free(body);
        return NULL;
    }
    s->as.fn_stmt.name = name;
    s->as.fn_stmt.params = params;
    s->as.fn_stmt.param_count = param_count;
    s->as.fn_stmt.return_type = return_type;
    s->as.fn_stmt.body = body;
    return s;
}

Stmt *ast_stmt_block(Stmt **stmts, size_t count, int line, int column) {
    Stmt *s = alloc_stmt(STMT_BLOCK, line, column);
    if (s == NULL) {
        for (size_t i = 0; i < count; i++) {
            ast_stmt_free(stmts[i]);
        }
        free(stmts);
        return NULL;
    }
    s->as.block.stmts = stmts;
    s->as.block.count = count;
    return s;
}

Stmt *ast_stmt_if(Expr *condition, Stmt *then_branch, Stmt *else_branch, int line, int column) {
    Stmt *s = alloc_stmt(STMT_IF, line, column);
    if (s == NULL) {
        ast_expr_free(condition);
        ast_stmt_free(then_branch);
        ast_stmt_free(else_branch);
        return NULL;
    }
    s->as.if_stmt.condition = condition;
    s->as.if_stmt.then_branch = then_branch;
    s->as.if_stmt.else_branch = else_branch;
    return s;
}

Stmt *ast_stmt_while(Expr *condition, Stmt *body, int line, int column) {
    Stmt *s = alloc_stmt(STMT_WHILE, line, column);
    if (s == NULL) {
        ast_expr_free(condition);
        ast_stmt_free(body);
        return NULL;
    }
    s->as.while_stmt.condition = condition;
    s->as.while_stmt.body = body;
    return s;
}

Stmt *ast_stmt_return(Expr *value, int line, int column) {
    Stmt *s = alloc_stmt(STMT_RETURN, line, column);
    if (s == NULL) {
        ast_expr_free(value);
        return NULL;
    }
    s->as.return_stmt.value = value;
    return s;
}

Stmt *ast_stmt_print(Expr *value, int line, int column) {
    Stmt *s = alloc_stmt(STMT_PRINT, line, column);
    if (s == NULL) {
        ast_expr_free(value);
        return NULL;
    }
    s->as.print_stmt.value = value;
    return s;
}

Stmt *ast_stmt_expr(Expr *expr, int line, int column) {
    Stmt *s = alloc_stmt(STMT_EXPR, line, column);
    if (s == NULL) {
        ast_expr_free(expr);
        return NULL;
    }
    s->as.expr_stmt.expr = expr;
    return s;
}

void ast_program_init(Program *prog) {
    prog->stmts = NULL;
    prog->count = 0;
    prog->capacity = 0;
}

int ast_program_add(Program *prog, Stmt *stmt) {
    if (prog->count == prog->capacity) {
        size_t new_cap = (prog->capacity == 0) ? 16 : prog->capacity * 2;
        Stmt **grown = realloc(prog->stmts, new_cap * sizeof(*grown));
        if (grown == NULL) return 0;
        prog->stmts = grown;
        prog->capacity = new_cap;
    }
    prog->stmts[prog->count++] = stmt;
    return 1;
}

void ast_expr_free(Expr *expr) {
    if (expr == NULL) return;
    switch (expr->kind) {
        case EXPR_INT:
        case EXPR_FLOAT:
        case EXPR_BOOL:
            break;
        case EXPR_STRING:
            free(expr->as.string_lit.value);
            break;
        case EXPR_IDENT:
            free(expr->as.ident.name);
            break;
        case EXPR_UNARY:
            ast_expr_free(expr->as.unary.operand);
            break;
        case EXPR_BINARY:
            ast_expr_free(expr->as.binary.left);
            ast_expr_free(expr->as.binary.right);
            break;
        case EXPR_PIPE:
            ast_expr_free(expr->as.pipe.left);
            ast_expr_free(expr->as.pipe.right);
            break;
        case EXPR_ASSIGN:
            free(expr->as.assign.name);
            ast_expr_free(expr->as.assign.value);
            break;
        case EXPR_CALL:
            ast_expr_free(expr->as.call.callee);
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                ast_expr_free(expr->as.call.args[i]);
            }
            free(expr->as.call.args);
            break;
    }
    free(expr);
}

void ast_stmt_free(Stmt *stmt) {
    if (stmt == NULL) return;
    switch (stmt->kind) {
        case STMT_LET:
            free(stmt->as.let_stmt.name);
            free(stmt->as.let_stmt.type_name);
            ast_expr_free(stmt->as.let_stmt.initializer);
            break;
        case STMT_FN:
            free(stmt->as.fn_stmt.name);
            for (size_t i = 0; i < stmt->as.fn_stmt.param_count; i++) {
                free(stmt->as.fn_stmt.params[i].name);
                free(stmt->as.fn_stmt.params[i].type_name);
            }
            free(stmt->as.fn_stmt.params);
            free(stmt->as.fn_stmt.return_type);
            ast_stmt_free(stmt->as.fn_stmt.body);
            break;
        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                ast_stmt_free(stmt->as.block.stmts[i]);
            }
            free(stmt->as.block.stmts);
            break;
        case STMT_IF:
            ast_expr_free(stmt->as.if_stmt.condition);
            ast_stmt_free(stmt->as.if_stmt.then_branch);
            ast_stmt_free(stmt->as.if_stmt.else_branch);
            break;
        case STMT_WHILE:
            ast_expr_free(stmt->as.while_stmt.condition);
            ast_stmt_free(stmt->as.while_stmt.body);
            break;
        case STMT_RETURN:
            ast_expr_free(stmt->as.return_stmt.value);
            break;
        case STMT_PRINT:
            ast_expr_free(stmt->as.print_stmt.value);
            break;
        case STMT_EXPR:
            ast_expr_free(stmt->as.expr_stmt.expr);
            break;
    }
    free(stmt);
}

void ast_program_free(Program *prog) {
    if (prog == NULL) return;
    for (size_t i = 0; i < prog->count; i++) {
        ast_stmt_free(prog->stmts[i]);
    }
    free(prog->stmts);
    prog->stmts = NULL;
    prog->count = 0;
    prog->capacity = 0;
}

/* ---------- Tree printing ---------- */

#define MAX_PRINT_DEPTH 1024

typedef struct {
    int has_more[MAX_PRINT_DEPTH];
} PrintCtx;

static const char *op_symbol(TokenType op) {
    switch (op) {
        case TOK_PLUS:    return "+";
        case TOK_MINUS:   return "-";
        case TOK_STAR:    return "*";
        case TOK_SLASH:   return "/";
        case TOK_PERCENT: return "%";
        case TOK_EQ:      return "=";
        case TOK_NEQ:     return "!=";
        case TOK_LT:      return "<";
        case TOK_LE:      return "<=";
        case TOK_GT:      return ">";
        case TOK_GE:      return ">=";
        case TOK_AND:     return "and";
        case TOK_OR:      return "or";
        case TOK_NOT:     return "not";
        case TOK_PIPE:    return "|>";
        default:          return token_name(op);
    }
}

static void print_prefix(const PrintCtx *ctx, size_t depth, int is_last) {
    for (size_t i = 0; i < depth; i++) {
        printf("%s", ctx->has_more[i] ? "│   " : "    ");
    }
    printf("%s", is_last ? "└── " : "├── ");
}

static size_t push_branch(PrintCtx *ctx, size_t depth, int is_last) {
    if (depth < MAX_PRINT_DEPTH) {
        ctx->has_more[depth] = !is_last;
    }
    return depth + 1;
}

static void print_expr(const Expr *expr, PrintCtx *ctx, size_t depth, int is_last) {
    print_prefix(ctx, depth, is_last);
    if (expr == NULL) {
        printf("<null expr>\n");
        return;
    }

    size_t child_depth = push_branch(ctx, depth, is_last);

    switch (expr->kind) {
        case EXPR_INT:
            printf("Int %lld (%d:%d)\n", expr->as.int_lit.value, expr->line, expr->column);
            break;
        case EXPR_FLOAT:
            printf("Float %g (%d:%d)\n", expr->as.float_lit.value, expr->line, expr->column);
            break;
        case EXPR_STRING:
            printf("String %s (%d:%d)\n", expr->as.string_lit.value, expr->line, expr->column);
            break;
        case EXPR_BOOL:
            printf("Bool %s (%d:%d)\n",
                   expr->as.bool_lit.value ? "true" : "false", expr->line, expr->column);
            break;
        case EXPR_IDENT:
            printf("Ident %s (%d:%d)\n", expr->as.ident.name, expr->line, expr->column);
            break;
        case EXPR_UNARY:
            printf("Unary (%s) (%d:%d)\n",
                   op_symbol(expr->as.unary.op), expr->line, expr->column);
            print_expr(expr->as.unary.operand, ctx, child_depth, 1);
            break;
        case EXPR_BINARY:
            printf("Binary (%s) (%d:%d)\n",
                   op_symbol(expr->as.binary.op), expr->line, expr->column);
            print_expr(expr->as.binary.left, ctx, child_depth, 0);
            print_expr(expr->as.binary.right, ctx, child_depth, 1);
            break;
        case EXPR_PIPE:
            printf("Pipe (|>) (%d:%d)\n", expr->line, expr->column);
            print_expr(expr->as.pipe.left, ctx, child_depth, 0);
            print_expr(expr->as.pipe.right, ctx, child_depth, 1);
            break;
        case EXPR_ASSIGN:
            printf("Assign %s := (%d:%d)\n",
                   expr->as.assign.name, expr->line, expr->column);
            print_expr(expr->as.assign.value, ctx, child_depth, 1);
            break;
        case EXPR_CALL:
            printf("Call (%zu arg%s) (%d:%d)\n",
                   expr->as.call.arg_count,
                   expr->as.call.arg_count == 1 ? "" : "s",
                   expr->line, expr->column);
            print_expr(expr->as.call.callee, ctx, child_depth, expr->as.call.arg_count == 0);
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                print_expr(expr->as.call.args[i], ctx, child_depth,
                           i + 1 == expr->as.call.arg_count);
            }
            break;
    }
}

static void print_stmt(const Stmt *stmt, PrintCtx *ctx, size_t depth, int is_last) {
    print_prefix(ctx, depth, is_last);
    if (stmt == NULL) {
        printf("<null stmt>\n");
        return;
    }

    size_t child_depth = push_branch(ctx, depth, is_last);

    switch (stmt->kind) {
        case STMT_LET:
            if (stmt->as.let_stmt.type_name != NULL) {
                printf("LetStmt %s: %s (%d:%d)\n",
                       stmt->as.let_stmt.name, stmt->as.let_stmt.type_name,
                       stmt->line, stmt->column);
            } else {
                printf("LetStmt %s (%d:%d)\n",
                       stmt->as.let_stmt.name, stmt->line, stmt->column);
            }
            print_expr(stmt->as.let_stmt.initializer, ctx, child_depth, 1);
            break;

        case STMT_FN:
            printf("FnDecl %s(", stmt->as.fn_stmt.name);
            for (size_t i = 0; i < stmt->as.fn_stmt.param_count; i++) {
                if (i > 0) printf(", ");
                printf("%s", stmt->as.fn_stmt.params[i].name);
                if (stmt->as.fn_stmt.params[i].type_name != NULL) {
                    printf(": %s", stmt->as.fn_stmt.params[i].type_name);
                }
            }
            printf(")");
            if (stmt->as.fn_stmt.return_type != NULL) {
                printf(" -> %s", stmt->as.fn_stmt.return_type);
            }
            printf(" (%d:%d)\n", stmt->line, stmt->column);
            print_stmt(stmt->as.fn_stmt.body, ctx, child_depth, 1);
            break;

        case STMT_BLOCK:
            printf("Block (%zu stmt%s) (%d:%d)\n",
                   stmt->as.block.count,
                   stmt->as.block.count == 1 ? "" : "s",
                   stmt->line, stmt->column);
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                print_stmt(stmt->as.block.stmts[i], ctx, child_depth,
                           i + 1 == stmt->as.block.count);
            }
            break;

        case STMT_IF:
            printf("IfStmt (%d:%d)\n", stmt->line, stmt->column);
            print_expr(stmt->as.if_stmt.condition, ctx, child_depth, 0);
            print_stmt(stmt->as.if_stmt.then_branch, ctx, child_depth,
                       stmt->as.if_stmt.else_branch == NULL);
            if (stmt->as.if_stmt.else_branch != NULL) {
                print_stmt(stmt->as.if_stmt.else_branch, ctx, child_depth, 1);
            }
            break;

        case STMT_WHILE:
            printf("WhileStmt (%d:%d)\n", stmt->line, stmt->column);
            print_expr(stmt->as.while_stmt.condition, ctx, child_depth, 0);
            print_stmt(stmt->as.while_stmt.body, ctx, child_depth, 1);
            break;

        case STMT_RETURN:
            printf("ReturnStmt (%d:%d)\n", stmt->line, stmt->column);
            if (stmt->as.return_stmt.value != NULL) {
                print_expr(stmt->as.return_stmt.value, ctx, child_depth, 1);
            }
            break;

        case STMT_PRINT:
            printf("PrintStmt (%d:%d)\n", stmt->line, stmt->column);
            print_expr(stmt->as.print_stmt.value, ctx, child_depth, 1);
            break;

        case STMT_EXPR:
            printf("ExprStmt (%d:%d)\n", stmt->line, stmt->column);
            print_expr(stmt->as.expr_stmt.expr, ctx, child_depth, 1);
            break;
    }
}

void ast_print_program(const Program *prog) {
    printf("Program (%zu statement%s)\n",
           prog->count, prog->count == 1 ? "" : "s");
    PrintCtx ctx;
    for (size_t i = 0; i < prog->count; i++) {
        print_stmt(prog->stmts[i], &ctx, 0, i + 1 == prog->count);
    }
}
