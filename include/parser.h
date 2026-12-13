#ifndef MYCOMPILER_PARSER_H
#define MYCOMPILER_PARSER_H

#include "ast.h"
#include "lexer.h"

typedef struct {
    Lexer *lexer;
    Token current;
    Token previous;
    int had_error;
    int panic_mode;
} Parser;

/** Initialize a parser using an already-initialized Lexer. */
void parser_init(Parser *parser, Lexer *lexer);

/**
 * Parse all top-level statements into prog.
 * Returns 1 if parsing succeeded with no syntax errors, 0 otherwise.
 */
int parse_program(Parser *parser, Program *prog);

#endif /* MYCOMPILER_PARSER_H */
