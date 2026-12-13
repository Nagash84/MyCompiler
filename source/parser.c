#include "parser.h"

#include <stdio.h>
#include <stdlib.h>

enum {
    PREC_NONE = 0,
    PREC_PIPE,       /* |> */
    PREC_OR,         /* or */
    PREC_AND,        /* and */
    PREC_EQUALITY,   /* = != */
    PREC_COMPARISON, /* < <= > >= */
    PREC_TERM,       /* + - */
    PREC_FACTOR      /* * / % */
};

static int infix_precedence(TokenType type) {
    switch (type) {
        case TOK_PIPE:
            return PREC_PIPE;
        case TOK_OR:
            return PREC_OR;
        case TOK_AND:
            return PREC_AND;
        case TOK_EQ:
        case TOK_NEQ:
            return PREC_EQUALITY;
        case TOK_LT:
        case TOK_LE:
        case TOK_GT:
        case TOK_GE:
            return PREC_COMPARISON;
        case TOK_PLUS:
        case TOK_MINUS:
            return PREC_TERM;
        case TOK_STAR:
        case TOK_SLASH:
        case TOK_PERCENT:
            return PREC_FACTOR;
        default:
            return PREC_NONE;
    }
}

static void error_at(Parser *p, const Token *tok, const char *message) {
    if (p->panic_mode) return;
    p->panic_mode = 1;
    p->had_error = 1;

    if (tok->type == TOK_ERROR) {
        fprintf(stderr, "[%d:%d] Lex error: %.*s\n",
                tok->line, tok->column, tok->length, tok->start);
        return;
    }

    if (tok->type == TOK_EOF) {
        fprintf(stderr, "[%d:%d] Parse error at end: %s\n",
                tok->line, tok->column, message);
    } else {
        fprintf(stderr, "[%d:%d] Parse error at '%.*s': %s\n",
                tok->line, tok->column, tok->length, tok->start, message);
    }
}

static void error_at_current(Parser *p, const char *message) {
    error_at(p, &p->current, message);
}

static void advance(Parser *p) {
    p->previous = p->current;
    for (;;) {
        p->current = next_token(p->lexer);
        if (p->current.type != TOK_ERROR) break;
        error_at_current(p, NULL);
    }
}

static int check(const Parser *p, TokenType type) {
    return p->current.type == type;
}

static int match(Parser *p, TokenType type) {
    if (!check(p, type)) return 0;
    advance(p);
    return 1;
}

static int consume(Parser *p, TokenType type, const char *message) {
    if (check(p, type)) {
        advance(p);
        return 1;
    }
    error_at_current(p, message);
    return 0;
}

static void synchronize(Parser *p) {
    p->panic_mode = 0;

    while (p->current.type != TOK_EOF) {
        if (p->previous.type == TOK_SEMICOLON) return;

        switch (p->current.type) {
            case TOK_FN:
            case TOK_LET:
            case TOK_IF:
            case TOK_WHILE:
            case TOK_RETURN:
            case TOK_PRINT:
            case TOK_RBRACE:
                return;
            default:
                break;
        }
        advance(p);
    }
}

static char *copy_token_text(const Token *tok) {
    return ast_strdup_slice(tok->start, tok->length);
}

static Expr *parse_expression(Parser *p);
static Stmt *parse_statement(Parser *p);

static Expr *parse_primary(Parser *p) {
    if (match(p, TOK_INT)) {
        Token tok = p->previous;
        long long value = strtoll(tok.start, NULL, 10);
        return ast_expr_int(value, tok.line, tok.column);
    }
    if (match(p, TOK_FLOAT)) {
        Token tok = p->previous;
        double value = strtod(tok.start, NULL);
        return ast_expr_float(value, tok.line, tok.column);
    }
    if (match(p, TOK_STRING)) {
        Token tok = p->previous;
        char *text = copy_token_text(&tok);
        if (text == NULL) return NULL;
        return ast_expr_string(text, tok.line, tok.column);
    }
    if (match(p, TOK_TRUE)) {
        return ast_expr_bool(1, p->previous.line, p->previous.column);
    }
    if (match(p, TOK_FALSE)) {
        return ast_expr_bool(0, p->previous.line, p->previous.column);
    }
    if (match(p, TOK_IDENT)) {
        Token tok = p->previous;
        char *name = copy_token_text(&tok);
        if (name == NULL) return NULL;
        return ast_expr_ident(name, tok.line, tok.column);
    }
    if (match(p, TOK_LPAREN)) {
        Expr *inner = parse_expression(p);
        if (inner == NULL) return NULL;
        if (!consume(p, TOK_RPAREN, "Expected ')' after expression")) {
            ast_expr_free(inner);
            return NULL;
        }
        return inner;
    }

    error_at_current(p, "Expected expression");
    return NULL;
}

static void free_expr_array(Expr **items, size_t count) {
    for (size_t i = 0; i < count; i++) {
        ast_expr_free(items[i]);
    }
    free(items);
}

static Expr *parse_call(Parser *p) {
    Expr *expr = parse_primary(p);
    if (expr == NULL) return NULL;

    while (match(p, TOK_LPAREN)) {
        Token lparen = p->previous;
        Expr **args = NULL;
        size_t count = 0;
        size_t capacity = 0;

        if (!check(p, TOK_RPAREN)) {
            for (;;) {
                Expr *arg = parse_expression(p);
                if (arg == NULL) {
                    free_expr_array(args, count);
                    ast_expr_free(expr);
                    return NULL;
                }
                if (count == capacity) {
                    size_t new_cap = (capacity == 0) ? 4 : capacity * 2;
                    Expr **grown = realloc(args, new_cap * sizeof(*grown));
                    if (grown == NULL) {
                        ast_expr_free(arg);
                        free_expr_array(args, count);
                        ast_expr_free(expr);
                        return NULL;
                    }
                    args = grown;
                    capacity = new_cap;
                }
                args[count++] = arg;
                if (!match(p, TOK_COMMA)) break;
            }
        }

        if (!consume(p, TOK_RPAREN, "Expected ')' after arguments")) {
            free_expr_array(args, count);
            ast_expr_free(expr);
            return NULL;
        }

        expr = ast_expr_call(expr, args, count, lparen.line, lparen.column);
        if (expr == NULL) return NULL;
    }

    return expr;
}

static Expr *parse_unary(Parser *p) {
    if (match(p, TOK_MINUS) || match(p, TOK_NOT)) {
        Token op = p->previous;
        Expr *operand = parse_unary(p);
        if (operand == NULL) return NULL;
        return ast_expr_unary(op.type, operand, op.line, op.column);
    }
    return parse_call(p);
}

static Expr *parse_binary(Parser *p, int min_prec) {
    Expr *left = parse_unary(p);
    if (left == NULL) return NULL;

    for (;;) {
        int prec = infix_precedence(p->current.type);
        if (prec < min_prec) break;

        Token op = p->current;
        advance(p);

        Expr *right = parse_binary(p, prec + 1);
        if (right == NULL) {
            ast_expr_free(left);
            return NULL;
        }

        if (op.type == TOK_PIPE) {
            left = ast_expr_pipe(left, right, op.line, op.column);
        } else {
            left = ast_expr_binary(op.type, left, right, op.line, op.column);
        }
        if (left == NULL) return NULL;
    }

    return left;
}

static Expr *parse_assignment(Parser *p) {
    Expr *expr = parse_binary(p, PREC_PIPE);
    if (expr == NULL) return NULL;

    if (match(p, TOK_ASSIGN)) {
        Token assign_tok = p->previous;
        Expr *value = parse_assignment(p);
        if (expr->kind != EXPR_IDENT) {
            error_at(p, &assign_tok, "Invalid assignment target");
            ast_expr_free(expr);
            ast_expr_free(value);
            return NULL;
        }
        if (value == NULL) {
            ast_expr_free(expr);
            return NULL;
        }
        char *name = expr->as.ident.name;
        expr->as.ident.name = NULL;
        ast_expr_free(expr);
        return ast_expr_assign(name, value, assign_tok.line, assign_tok.column);
    }

    return expr;
}

static Expr *parse_expression(Parser *p) {
    return parse_assignment(p);
}

static void free_stmt_array(Stmt **stmts, size_t count) {
    for (size_t i = 0; i < count; i++) {
        ast_stmt_free(stmts[i]);
    }
    free(stmts);
}

static Stmt *parse_block(Parser *p) {
    Token lbrace = p->previous;
    Stmt **stmts = NULL;
    size_t count = 0;
    size_t capacity = 0;

    while (!check(p, TOK_RBRACE) && !check(p, TOK_EOF)) {
        Stmt *stmt = parse_statement(p);
        if (stmt != NULL) {
            if (count == capacity) {
                size_t new_cap = (capacity == 0) ? 8 : capacity * 2;
                Stmt **grown = realloc(stmts, new_cap * sizeof(*grown));
                if (grown == NULL) {
                    ast_stmt_free(stmt);
                    free_stmt_array(stmts, count);
                    p->had_error = 1;
                    return NULL;
                }
                stmts = grown;
                capacity = new_cap;
            }
            stmts[count++] = stmt;
        }
        if (p->panic_mode) {
            synchronize(p);
        }
    }

    if (!consume(p, TOK_RBRACE, "Expected '}' after block")) {
        free_stmt_array(stmts, count);
        return NULL;
    }

    return ast_stmt_block(stmts, count, lbrace.line, lbrace.column);
}

static int parse_optional_type(Parser *p, char **out_type, const char *err_msg) {
    *out_type = NULL;
    if (!match(p, TOK_COLON)) return 1;
    if (!consume(p, TOK_IDENT, err_msg)) return 0;
    *out_type = copy_token_text(&p->previous);
    return *out_type != NULL;
}

static void free_params(Param *params, size_t count) {
    for (size_t i = 0; i < count; i++) {
        free(params[i].name);
        free(params[i].type_name);
    }
    free(params);
}

static Stmt *parse_fn_decl(Parser *p) {
    Token fn_tok = p->previous;

    if (!consume(p, TOK_IDENT, "Expected function name")) return NULL;
    char *name = copy_token_text(&p->previous);
    if (name == NULL) return NULL;

    if (!consume(p, TOK_LPAREN, "Expected '(' after function name")) {
        free(name);
        return NULL;
    }

    Param *params = NULL;
    size_t param_count = 0;
    size_t param_cap = 0;

    if (!check(p, TOK_RPAREN)) {
        for (;;) {
            if (!consume(p, TOK_IDENT, "Expected parameter name")) {
                free_params(params, param_count);
                free(name);
                return NULL;
            }
            char *param_name = copy_token_text(&p->previous);
            char *param_type = NULL;
            if (param_name == NULL ||
                !parse_optional_type(p, &param_type, "Expected parameter type after ':'")) {
                free(param_name);
                free(param_type);
                free_params(params, param_count);
                free(name);
                return NULL;
            }

            if (param_count == param_cap) {
                size_t new_cap = (param_cap == 0) ? 4 : param_cap * 2;
                Param *grown = realloc(params, new_cap * sizeof(*grown));
                if (grown == NULL) {
                    free(param_name);
                    free(param_type);
                    free_params(params, param_count);
                    free(name);
                    return NULL;
                }
                params = grown;
                param_cap = new_cap;
            }
            params[param_count].name = param_name;
            params[param_count].type_name = param_type;
            param_count++;

            if (!match(p, TOK_COMMA)) break;
        }
    }

    if (!consume(p, TOK_RPAREN, "Expected ')' after parameters")) {
        free_params(params, param_count);
        free(name);
        return NULL;
    }

    char *return_type = NULL;
    if (match(p, TOK_ARROW)) {
        if (!consume(p, TOK_IDENT, "Expected return type after '->'")) {
            free_params(params, param_count);
            free(name);
            return NULL;
        }
        return_type = copy_token_text(&p->previous);
        if (return_type == NULL) {
            free_params(params, param_count);
            free(name);
            return NULL;
        }
    }

    if (!consume(p, TOK_LBRACE, "Expected '{' before function body")) {
        free(return_type);
        free_params(params, param_count);
        free(name);
        return NULL;
    }

    Stmt *body = parse_block(p);
    if (body == NULL) {
        free(return_type);
        free_params(params, param_count);
        free(name);
        return NULL;
    }

    return ast_stmt_fn(name, params, param_count, return_type, body,
                       fn_tok.line, fn_tok.column);
}

static Stmt *parse_let_stmt(Parser *p) {
    Token let_tok = p->previous;

    if (!consume(p, TOK_IDENT, "Expected variable name")) return NULL;
    char *name = copy_token_text(&p->previous);
    if (name == NULL) return NULL;

    char *type_name = NULL;
    if (!parse_optional_type(p, &type_name, "Expected type name after ':'")) {
        free(name);
        free(type_name);
        return NULL;
    }

    if (!consume(p, TOK_ASSIGN, "Expected ':=' in variable declaration")) {
        free(name);
        free(type_name);
        return NULL;
    }

    Expr *init = parse_expression(p);
    if (init == NULL) {
        free(name);
        free(type_name);
        return NULL;
    }

    if (!consume(p, TOK_SEMICOLON, "Expected ';' after variable declaration")) {
        free(name);
        free(type_name);
        ast_expr_free(init);
        return NULL;
    }

    return ast_stmt_let(name, type_name, init, let_tok.line, let_tok.column);
}

static Stmt *parse_if_stmt(Parser *p) {
    Token if_tok = p->previous;

    Expr *cond = parse_expression(p);
    if (cond == NULL) return NULL;

    if (!consume(p, TOK_LBRACE, "Expected '{' after if condition")) {
        ast_expr_free(cond);
        return NULL;
    }
    Stmt *then_branch = parse_block(p);
    if (then_branch == NULL) {
        ast_expr_free(cond);
        return NULL;
    }

    Stmt *else_branch = NULL;
    if (match(p, TOK_ELSE)) {
        if (match(p, TOK_IF)) {
            else_branch = parse_if_stmt(p);
        } else if (consume(p, TOK_LBRACE, "Expected '{' or 'if' after 'else'")) {
            else_branch = parse_block(p);
        }
        if (else_branch == NULL) {
            ast_expr_free(cond);
            ast_stmt_free(then_branch);
            return NULL;
        }
    }

    return ast_stmt_if(cond, then_branch, else_branch, if_tok.line, if_tok.column);
}

static Stmt *parse_while_stmt(Parser *p) {
    Token while_tok = p->previous;

    Expr *cond = parse_expression(p);
    if (cond == NULL) return NULL;

    if (!consume(p, TOK_LBRACE, "Expected '{' after while condition")) {
        ast_expr_free(cond);
        return NULL;
    }

    Stmt *body = parse_block(p);
    if (body == NULL) {
        ast_expr_free(cond);
        return NULL;
    }

    return ast_stmt_while(cond, body, while_tok.line, while_tok.column);
}

static Stmt *parse_return_stmt(Parser *p) {
    Token ret_tok = p->previous;
    Expr *value = NULL;

    if (!check(p, TOK_SEMICOLON)) {
        value = parse_expression(p);
        if (value == NULL) return NULL;
    }

    if (!consume(p, TOK_SEMICOLON, "Expected ';' after return statement")) {
        ast_expr_free(value);
        return NULL;
    }

    return ast_stmt_return(value, ret_tok.line, ret_tok.column);
}

static Stmt *parse_print_stmt(Parser *p) {
    Token print_tok = p->previous;

    Expr *value = parse_expression(p);
    if (value == NULL) return NULL;

    if (!consume(p, TOK_SEMICOLON, "Expected ';' after print statement")) {
        ast_expr_free(value);
        return NULL;
    }

    return ast_stmt_print(value, print_tok.line, print_tok.column);
}

static Stmt *parse_expr_stmt(Parser *p) {
    int line = p->current.line;
    int column = p->current.column;

    Expr *expr = parse_expression(p);
    if (expr == NULL) return NULL;

    if (!consume(p, TOK_SEMICOLON, "Expected ';' after expression")) {
        ast_expr_free(expr);
        return NULL;
    }

    return ast_stmt_expr(expr, line, column);
}

static Stmt *parse_statement(Parser *p) {
    if (match(p, TOK_FN)) return parse_fn_decl(p);
    if (match(p, TOK_LET)) return parse_let_stmt(p);
    if (match(p, TOK_IF)) return parse_if_stmt(p);
    if (match(p, TOK_WHILE)) return parse_while_stmt(p);
    if (match(p, TOK_RETURN)) return parse_return_stmt(p);
    if (match(p, TOK_PRINT)) return parse_print_stmt(p);
    if (match(p, TOK_LBRACE)) return parse_block(p);
    return parse_expr_stmt(p);
}

void parser_init(Parser *parser, Lexer *lexer) {
    parser->lexer = lexer;
    parser->had_error = 0;
    parser->panic_mode = 0;
    parser->current.type = TOK_EOF;
    parser->previous.type = TOK_EOF;
    advance(parser);
}

int parse_program(Parser *parser, Program *prog) {
    ast_program_init(prog);

    while (!check(parser, TOK_EOF)) {
        Stmt *stmt = parse_statement(parser);
        if (stmt != NULL) {
            if (!ast_program_add(prog, stmt)) {
                ast_stmt_free(stmt);
                parser->had_error = 1;
                break;
            }
        }
        if (parser->panic_mode) {
            synchronize(parser);
        }
    }

    return !parser->had_error;
}
