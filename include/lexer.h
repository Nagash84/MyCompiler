#ifndef MYCOMPILER_LEXER_H
#define MYCOMPILER_LEXER_H

typedef enum {
    TOK_EOF, TOK_ERROR,

    /* literals and identifiers */
    TOK_IDENT, TOK_INT, TOK_FLOAT, TOK_STRING,

    /* keywords */
    TOK_LET, TOK_FN, TOK_IF, TOK_ELSE, TOK_WHILE,
    TOK_RETURN, TOK_PRINT, TOK_TRUE, TOK_FALSE,
    TOK_AND, TOK_OR, TOK_NOT,

    /* arithmetic */
    TOK_PLUS, TOK_MINUS, TOK_STAR, TOK_SLASH, TOK_PERCENT,

    /* assignment, comparison, other operators */
    TOK_ASSIGN,          /* := */
    TOK_EQ, TOK_NEQ,     /* =  != */
    TOK_LT, TOK_LE,      /* <  <= */
    TOK_GT, TOK_GE,      /* >  >= */
    TOK_ARROW,           /* -> */
    TOK_PIPE,            /* |> */

    /* delimiters */
    TOK_LPAREN, TOK_RPAREN, TOK_LBRACE, TOK_RBRACE,
    TOK_COMMA, TOK_SEMICOLON, TOK_COLON
} TokenType;

typedef struct {
    TokenType type;
    const char *start;
    int length;
    int line;
    int column;
} Token;

typedef struct {
    const char *start;   //start of the lexeme being scanned
    const char *current; //the character being looked at
    int line;
    int column;
    int start_line;
    int start_column;
} Lexer;

/** Initialize a lexer to scan the null-terminated source string. */
void lexer_init(Lexer *lx, const char *source);

/** Scan and return the next token from the lexer's source buffer. */
Token next_token(Lexer *lx);

/** Return a human-readable name for the given TokenType. */
const char *token_name(TokenType type);

#endif /* MYCOMPILER_LEXER_H */
