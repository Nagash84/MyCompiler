#ifndef MYCOMPILER_AST_H
#define MYCOMPILER_AST_H

#include <stddef.h>
#include "lexer.h"

typedef struct Expr Expr;
typedef struct Stmt Stmt;

typedef enum {
    EXPR_INT,
    EXPR_FLOAT,
    EXPR_STRING,
    EXPR_BOOL,
    EXPR_IDENT,
    EXPR_UNARY,
    EXPR_BINARY,
    EXPR_PIPE,
    EXPR_ASSIGN,
    EXPR_CALL
} ExprKind;

struct Expr {
    ExprKind kind;
    int line;
    int column;
    union {
        struct { long long value; } int_lit;
        struct { double value; } float_lit;
        struct { char *value; } string_lit;
        struct { int value; } bool_lit;
        struct { char *name; } ident;
        struct { TokenType op; Expr *operand; } unary;
        struct { TokenType op; Expr *left; Expr *right; } binary;
        struct { Expr *left; Expr *right; } pipe;
        struct { char *name; Expr *value; } assign;
        struct { Expr *callee; Expr **args; size_t arg_count; } call;
    } as;
};

typedef struct {
    char *name;
    char *type_name; /* NULL when omitted */
} Param;

typedef enum {
    STMT_LET,
    STMT_FN,
    STMT_BLOCK,
    STMT_IF,
    STMT_WHILE,
    STMT_RETURN,
    STMT_PRINT,
    STMT_EXPR
} StmtKind;

struct Stmt {
    StmtKind kind;
    int line;
    int column;
    union {
        struct {
            char *name;
            char *type_name; /* NULL when omitted */
            Expr *initializer;
        } let_stmt;
        struct {
            char *name;
            Param *params;
            size_t param_count;
            char *return_type; /* NULL when omitted */
            Stmt *body;        /* STMT_BLOCK */
        } fn_stmt;
        struct {
            Stmt **stmts;
            size_t count;
        } block;
        struct {
            Expr *condition;
            Stmt *then_branch;
            Stmt *else_branch; /* NULL when omitted */
        } if_stmt;
        struct {
            Expr *condition;
            Stmt *body;
        } while_stmt;
        struct {
            Expr *value; /* NULL for bare 'return;' */
        } return_stmt;
        struct {
            Expr *value;
        } print_stmt;
        struct {
            Expr *expr;
        } expr_stmt;
    } as;
};

typedef struct {
    Stmt **stmts;
    size_t count;
    size_t capacity;
} Program;

/** Duplicate a slice of source text into a newly allocated C string. */
char *ast_strdup_slice(const char *start, int length);

Expr *ast_expr_int(long long value, int line, int column);
Expr *ast_expr_float(double value, int line, int column);
Expr *ast_expr_string(char *value, int line, int column);
Expr *ast_expr_bool(int value, int line, int column);
Expr *ast_expr_ident(char *name, int line, int column);
Expr *ast_expr_unary(TokenType op, Expr *operand, int line, int column);
Expr *ast_expr_binary(TokenType op, Expr *left, Expr *right, int line, int column);
Expr *ast_expr_pipe(Expr *left, Expr *right, int line, int column);
Expr *ast_expr_assign(char *name, Expr *value, int line, int column);
Expr *ast_expr_call(Expr *callee, Expr **args, size_t arg_count, int line, int column);

Stmt *ast_stmt_let(char *name, char *type_name, Expr *initializer, int line, int column);
Stmt *ast_stmt_fn(char *name, Param *params, size_t param_count, char *return_type,
                  Stmt *body, int line, int column);
Stmt *ast_stmt_block(Stmt **stmts, size_t count, int line, int column);
Stmt *ast_stmt_if(Expr *condition, Stmt *then_branch, Stmt *else_branch, int line, int column);
Stmt *ast_stmt_while(Expr *condition, Stmt *body, int line, int column);
Stmt *ast_stmt_return(Expr *value, int line, int column);
Stmt *ast_stmt_print(Expr *value, int line, int column);
Stmt *ast_stmt_expr(Expr *expr, int line, int column);

void ast_program_init(Program *prog);
int ast_program_add(Program *prog, Stmt *stmt);
void ast_expr_free(Expr *expr);
void ast_stmt_free(Stmt *stmt);
void ast_program_free(Program *prog);

/** Print the full AST / parse tree to stdout. */
void ast_print_program(const Program *prog);

#endif /* MYCOMPILER_AST_H */
