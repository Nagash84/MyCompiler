#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "lexer.h"
#include "parser.h"

/**
 * Read all bytes from stream into a heap-allocated null-terminated buffer.
 * Returns NULL on allocation or I/O failure.
 */
static char *read_stream(FILE *stream, const char *label) {
    size_t capacity = 1024;
    size_t length = 0;
    char *buffer = malloc(capacity);
    if (buffer == NULL) {
        fprintf(stderr, "Not enough memory to read input\n");
        return NULL;
    }

    int c;
    while ((c = fgetc(stream)) != EOF) {
        if (length + 1 >= capacity) {      /* full? double the buffer */
            if (capacity > SIZE_MAX / 2) {
                fprintf(stderr, "Input too large to read into memory\n");
                free(buffer);
                return NULL;
            }
            capacity *= 2;
            char *bigger = realloc(buffer, capacity);
            if (bigger == NULL) {
                fprintf(stderr, "Not enough memory to read input\n");
                free(buffer);
                return NULL;
            }
            buffer = bigger;
        }
        buffer[length++] = (char)c;
    }

    if (ferror(stream)) {
        fprintf(stderr, "Error reading '%s': %s\n", label, strerror(errno));
        free(buffer);
        return NULL;
    }

    buffer[length] = '\0';                 /* end marker: the lexer depends on this */
    return buffer;
}

/** Read the entire file at path into a heap-allocated null-terminated buffer. */
static char *read_file(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        fprintf(stderr, "Could not open '%s': %s\n", path, strerror(errno));
        return NULL;
    }

    char *buffer = read_stream(file, path);
    fclose(file);
    return buffer;
}

int main(int argc, char *argv[]) {
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [file]\n", argv[0]);
        return 64;
    }

    char *source = (argc == 2) ? read_file(argv[1]) : read_stream(stdin, "stdin");
    if (source == NULL) return 74;

    Lexer lexer;
    lexer_init(&lexer, source);

    Parser parser;
    parser_init(&parser, &lexer);

    Program prog;
    int ok = parse_program(&parser, &prog);

    if (ok) {
        ast_print_program(&prog);
    }

    ast_program_free(&prog);
    free(source);   /* tokens pointed into source, so free it after AST cleanup */
    return ok ? 0 : 65;
}
