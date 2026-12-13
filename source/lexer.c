#include "lexer.h"

#include <stddef.h>
#include <string.h>

typedef struct {
    const char *name;
    TokenType type;
} Keyword;

static const Keyword keywords[] = {
    {.name = "let", .type = TOK_LET},
    {.name = "fn", .type = TOK_FN},
    {.name = "if", .type = TOK_IF},
    {.name = "else", .type = TOK_ELSE},
    {.name = "while", .type = TOK_WHILE},
    {.name = "return", .type = TOK_RETURN},
    {.name = "print", .type = TOK_PRINT},
    {.name = "true", .type = TOK_TRUE},
    {.name = "false", .type = TOK_FALSE},
    {.name = "and", .type = TOK_AND},
    {.name = "or", .type = TOK_OR},
    {.name = "not", .type = TOK_NOT},
    {.name = NULL, .type = TOK_EOF}
};

void lexer_init(Lexer *lx, const char *source) {
    lx->start = source;
    lx->current = source;
    lx->line = 1;
    lx->column = 1;
    lx->start_line = 1;
    lx->start_column = 1;
}

static int is_at_end(const Lexer *lx) {
    return *lx->current == '\0';
}

static char peek(const Lexer *lx) {
    return *lx->current;
}

static char peek_next(const Lexer *lx) {
    if (is_at_end(lx)) return '\0';
    return lx->current[1];
}

static char advance(Lexer *lx) {
    char c = *lx->current++;
    if (c == '\n') {
        lx->line++;
        lx->column = 1;
    } else {
        lx->column++;
    }
    return c;
}

static int match(Lexer *lx, char expected) {
    if (is_at_end(lx)) return 0;
    if (*lx->current != expected) return 0;
    advance(lx);
    return 1;
}

static int is_digit(char c) {
    return c >= '0' && c <= '9';
}

static int is_alpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static int is_alnum(char c) {
    return is_alpha(c) || is_digit(c);
}

// Token creation

static Token make_token(const Lexer *lx, TokenType type) {
    Token t;
    t.type = type;
    t.start = lx->start;
    t.length = (int)(lx->current - lx->start);
    t.line = lx->start_line;
    t.column = lx->start_column;
    return t;
}

static Token error_token(const Lexer *lx, const char *message) {
    Token t;
    t.type = TOK_ERROR;
    t.start = message;
    t.length = (int)strlen(message);
    t.line = lx->start_line;
    t.column = lx->start_column;
    return t;
}

static void skip_whitespace_and_comments(Lexer *lx) {
    for (;;) {
        char c = peek(lx);
        switch (c) {
            case ' ':
            case '\r':
            case '\t':
            case '\n':
                advance(lx);
                break;
            case '#':
                while (peek(lx) != '\n' && !is_at_end(lx)) {
                    advance(lx);
                }
                break;
            default:
                return;
        }
    }
}

static Token scan_number(Lexer *lx) {
    while (is_digit(peek(lx))) advance(lx);

    /* a decimal part needs a digit after the dot */
    if (peek(lx) == '.' && is_digit(peek_next(lx))) {
        advance(lx);  /* consume the '.' */
        while (is_digit(peek(lx))) advance(lx);
        return make_token(lx, TOK_FLOAT);
    }
    return make_token(lx, TOK_INT);
}

static TokenType identifier_type(const Lexer *lx) {
    int length = (int)(lx->current - lx->start);

    for (int i = 0; keywords[i].name != NULL; i++) {
        if ((int)strlen(keywords[i].name) == length &&
            memcmp(lx->start, keywords[i].name, length) == 0) {
            return keywords[i].type;
        }
    }
    return TOK_IDENT;
}

static Token scan_identifier(Lexer *lx) {
    while (is_alnum(peek(lx))) advance(lx);
    return make_token(lx, identifier_type(lx));
}

static Token scan_string(Lexer *lx) {
    while (peek(lx) != '"' && !is_at_end(lx)) {
        if (peek(lx) == '\n') {
            return error_token(lx, "Unterminated string");
        }
        if (peek(lx) == '\\') {
            advance(lx);                 /* consume the backslash */
            if (is_at_end(lx)) break;
            if (peek(lx) == '\n') {
                return error_token(lx, "Unterminated string");
            }
        }
        advance(lx);                     /* consume the char (or escaped char) */
    }

    if (is_at_end(lx)) {
        return error_token(lx, "Unterminated string");
    }

    advance(lx);  /* closing quote */
    return make_token(lx, TOK_STRING);
}

Token next_token(Lexer *lx) {
    skip_whitespace_and_comments(lx);

    /* mark the start of the token */
    lx->start = lx->current;
    lx->start_line = lx->line;
    lx->start_column = lx->column;

    if (is_at_end(lx)) return make_token(lx, TOK_EOF);

    char c = advance(lx);

    if (is_digit(c)) return scan_number(lx);
    if (is_alpha(c)) return scan_identifier(lx);

    switch (c) {
        /* single-character tokens */
        case '(': return make_token(lx, TOK_LPAREN);
        case ')': return make_token(lx, TOK_RPAREN);
        case '{': return make_token(lx, TOK_LBRACE);
        case '}': return make_token(lx, TOK_RBRACE);
        case ',': return make_token(lx, TOK_COMMA);
        case ';': return make_token(lx, TOK_SEMICOLON);
        case '+': return make_token(lx, TOK_PLUS);
        case '*': return make_token(lx, TOK_STAR);
        case '/': return make_token(lx, TOK_SLASH);
        case '%': return make_token(lx, TOK_PERCENT);
        case '=': return make_token(lx, TOK_EQ);

            /* one or two characters */
        case ':':
            return make_token(lx, match(lx, '=') ? TOK_ASSIGN : TOK_COLON);
        case '-':
            return make_token(lx, match(lx, '>') ? TOK_ARROW : TOK_MINUS);
        case '<':
            return make_token(lx, match(lx, '=') ? TOK_LE : TOK_LT);
        case '>':
            return make_token(lx, match(lx, '=') ? TOK_GE : TOK_GT);

            /* two characters required */
        case '!':
            if (match(lx, '=')) return make_token(lx, TOK_NEQ);
            return error_token(lx, "Expected '=' after '!'");
        case '|':
            if (match(lx, '>')) return make_token(lx, TOK_PIPE);
            return error_token(lx, "Expected '>' after '|'");

        case '"':
            return scan_string(lx);
    }

    return error_token(lx, "Unexpected character");
}

#define CASE(t) case t: return #t;

const char *token_name(TokenType type) {
    switch (type) {
        CASE(TOK_EOF) CASE(TOK_ERROR)
        CASE(TOK_IDENT) CASE(TOK_INT) CASE(TOK_FLOAT) CASE(TOK_STRING)
        CASE(TOK_LET) CASE(TOK_FN) CASE(TOK_IF) CASE(TOK_ELSE)
        CASE(TOK_WHILE) CASE(TOK_RETURN) CASE(TOK_PRINT)
        CASE(TOK_TRUE) CASE(TOK_FALSE)
        CASE(TOK_AND) CASE(TOK_OR) CASE(TOK_NOT)
        CASE(TOK_PLUS) CASE(TOK_MINUS) CASE(TOK_STAR)
        CASE(TOK_SLASH) CASE(TOK_PERCENT)
        CASE(TOK_ASSIGN) CASE(TOK_EQ) CASE(TOK_NEQ)
        CASE(TOK_LT) CASE(TOK_LE) CASE(TOK_GT) CASE(TOK_GE)
        CASE(TOK_ARROW) CASE(TOK_PIPE)
        CASE(TOK_LPAREN) CASE(TOK_RPAREN) CASE(TOK_LBRACE) CASE(TOK_RBRACE)
        CASE(TOK_COMMA) CASE(TOK_SEMICOLON) CASE(TOK_COLON)
    }
    return "UNKNOWN";
}

#undef CASE
