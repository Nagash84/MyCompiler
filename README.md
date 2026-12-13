# MyCompiler

A compiler frontend written in C17. It currently implements **lexical analysis (tokenization)**, **recursive-descent + precedence-climbing parsing**, **Abstract Syntax Tree (AST) construction**, and **AST tree printing** from either a source file or standard input (`stdin`).

---

## 1. Project Structure

```text
MyCompiler/
├── CMakeLists.txt          # CMake build configuration (C17 target: MyCompiler)
├── README.md               # Project documentation and roadmap
├── include/
│   ├── lexer.h             # TokenType, Token, Lexer structs and lexer API
│   ├── ast.h               # Expr, Stmt, Param, Program AST types and API
│   └── parser.h            # Parser state and parse_program API
└── src/
    ├── main.c              # CLI entry point, file/stdin reader, AST driver
    ├── lexer.c             # Scanner: converts source text into Tokens
    ├── ast.c               # AST constructors, destructors, and tree printer
    └── parser.c            # Parser: converts Token stream into Program AST
```

### Module Responsibilities

| Module | Files | Responsibility |
| :--- | :--- | :--- |
| **Driver / I/O** | `src/main.c` | Parses CLI arguments (`[file]`), reads source bytes from a file or `stdin` into a null-terminated buffer, runs `Lexer` + `Parser`, prints the AST on success, frees memory, and returns sysexit-style status codes. |
| **Lexer** | `include/lexer.h`, `src/lexer.c` | Scans raw UTF-8/ASCII source text lazily on demand (`next_token`), skipping whitespace and `#` line comments, tracking 1-based `line` and `column` positions, and emitting `Token` values (or `TOK_ERROR` on invalid input). |
| **AST** | `include/ast.h`, `src/ast.c` | Defines tagged-union `Expr` and `Stmt` nodes, constructors that clean up owned children on allocation failure, recursive `*_free` destructors, and `ast_print_program` to render a visual tree. |
| **Parser** | `include/parser.h`, `src/parser.c` | Consumes tokens from `Lexer`, parses statements via recursive descent and expressions via precedence climbing, reports `[line:col]` errors with panic-mode `synchronize` recovery, and builds `Program`. |

---

## 2. Architecture & Data Flow

```mermaid
flowchart LR
    A["File or stdin"] -->|"read_file / read_stream"| B["Null-terminated source buffer"]
    B -->|"lexer_init"| C["Lexer"]
    C -->|"next_token (on demand)"| D["Parser"]
    D -->|"ast_expr_* / ast_stmt_*"| E["Program (AST)"]
    E -->|"ast_print_program"| F["Tree output (stdout)"]
    C -. "TOK_ERROR" .-> G["stderr (exit 65)"]
    D -. "Parse error + synchronize" .-> G
```

### Memory Ownership Rules
1. `read_stream` / `read_file` in `src/main.c` allocates the `source` buffer; `main` frees it at the end.
2. `Token.start` points directly into `source` (zero-copy) for identifiers, numbers, and strings, or to static string literals for `TOK_ERROR` messages.
3. During parsing, `ast_strdup_slice` copies identifier names, type names, and string literal text onto the heap so AST nodes own their strings independently.
4. `ast_program_free(&prog)` recursively frees every `Stmt`, `Expr`, `Param`, and owned string before `source` is freed.

---

## 3. Language Specification (Current Frontend)

### Lexical Rules (`src/lexer.c`)
- **Whitespace**: `' '`, `'\r'`, `'\t'`, `'\n'` (newlines increment `line` and reset `column` to `1`).
- **Comments**: `#` to end of line (`\n` or `EOF`).
- **Identifiers**: `[a-zA-Z_][a-zA-Z0-9_]*`.
- **Keywords**: `let`, `fn`, `if`, `else`, `while`, `return`, `print`, `true`, `false`, `and`, `or`, `not`.
- **Numbers**:
  - Integers (`TOK_INT`): `[0-9]+`
  - Floats (`TOK_FLOAT`): `[0-9]+ "." [0-9]+` (requires at least one digit after `.`)
- **Strings (`TOK_STRING`)**: `"..."` on a single line; supports `\` escapes (including `\"` and `\\`). Unescaped newlines and `\` followed immediately by `\n` or `EOF` produce an `"Unterminated string"` error token.
- **Operators & Delimiters**:
  - Arithmetic: `+`, `-`, `*`, `/`, `%`
  - Assignment & Type/Return markers: `:=`, `:`, `->`
  - Comparison: `=`, `!=`, `<`, `<=`, `>`, `>=`
  - Pipeline: `|>`
  - Delimiters: `(`, `)`, `{`, `}`, `,`, `;`

### Statements (`src/parser.c`)

```text
program        -> statement* EOF
statement      -> fn_decl
                | let_stmt
                | if_stmt
                | while_stmt
                | return_stmt
                | print_stmt
                | block
                | expr_stmt

fn_decl        -> "fn" IDENT "(" param_list? ")" ( "->" IDENT )? block
param_list     -> param ( "," param )*
param          -> IDENT ( ":" IDENT )?

let_stmt       -> "let" IDENT ( ":" IDENT )? ":=" expression ";"
if_stmt        -> "if" expression block ( "else" ( if_stmt | block ) )?
while_stmt     -> "while" expression block
return_stmt    -> "return" expression? ";"
print_stmt     -> "print" expression ";"
block          -> "{" statement* "}"
expr_stmt      -> expression ";"
```

### Expressions & Operator Precedence (Lowest to Highest)

| Precedence | Operators | Associativity | AST Node |
| :--- | :--- | :--- | :--- |
| 1 (lowest) | `:=` (requires identifier LHS) | Right | `EXPR_ASSIGN` |
| 2 | `\|>` (pipeline) | Left | `EXPR_PIPE` |
| 3 | `or` | Left | `EXPR_BINARY` |
| 4 | `and` | Left | `EXPR_BINARY` |
| 5 | `=`, `!=` | Left | `EXPR_BINARY` |
| 6 | `<`, `<=`, `>`, `>=` | Left | `EXPR_BINARY` |
| 7 | `+`, `-` | Left | `EXPR_BINARY` |
| 8 | `*`, `/`, `%` | Left | `EXPR_BINARY` |
| 9 | `-`, `not` (unary prefix) | Right | `EXPR_UNARY` |
| 10 | `callee(arg1, arg2, ...)` | Left | `EXPR_CALL` |
| 11 (highest) | `INT`, `FLOAT`, `STRING`, `true`, `false`, `IDENT`, `( expr )` | — | Literal / `EXPR_IDENT` |

---

## 4. How to Use the Compiler

### Step 1: Build the Compiler

#### Option A — Compile directly with `cc` / `gcc`
```bash
cc -std=c17 -Wall -Wextra -Werror -Wmissing-prototypes -Wstrict-prototypes \
  -Iinclude src/main.c src/lexer.c src/ast.c src/parser.c -o src/lexer
```

#### Option B — Build with CMake / CLion
`CMakeLists.txt` defines the `MyCompiler` target with C17 and `include/` on the header search path:
```bash
cmake -B cmake-build-debug
cmake --build cmake-build-debug
```

### Step 2: Run on a Source File or Standard Input (`stdin`)
```bash
# 1. Read and parse a source file
./src/lexer path/to/program.src

# 2. Read from redirected standard input
./src/lexer < path/to/program.src

# 3. Pipe a quick snippet directly via stdin
printf 'let x := 1 + 2 * 3;\nprint x;\n' | ./src/lexer
```

### Step 3: Understand the Output & Exit Codes
- **On success (`stdout`)**: The compiler prints the parsed `Program` tree with node kinds, values/operators, and 1-based `(line:column)` source positions.
- **On errors (`stderr`)**: Lex and parse errors print `[line:col]` diagnostics and exit without printing a partial tree; file/CLI errors print the OS error or usage line.

| Exit Code | Meaning |
| :--- | :--- |
| `0` | Success (AST printed to `stdout`) |
| `64` | Invalid CLI arguments (`Usage: <prog> [file]`) |
| `65` | Lex or parse error (`[line:col]` diagnostics printed to `stderr`) |
| `74` | File open, read, or memory allocation failure |

### Quick Walkthrough Example

Input (`demo.src`):
```text
fn add(a: int, b: int) -> int {
    return a + b;
}

let z := 10 |> add(5) |> double;
```

Command:
```bash
./src/lexer demo.src
```

Output:
```text
Program (2 statements)
├── FnDecl add(a: int, b: int) -> int (1:1)
│   └── Block (1 stmt) (1:31)
│       └── ReturnStmt (2:5)
│           └── Binary (+) (2:14)
│               ├── Ident a (2:12)
│               └── Ident b (2:16)
└── LetStmt z (5:1)
    └── Pipe (|>) (5:23)
        ├── Pipe (|>) (5:13)
        │   ├── Int 10 (5:10)
        │   └── Call (1 arg) (5:19)
        │       ├── Ident add (5:16)
        │       └── Int 5 (5:20)
        └── Ident double (5:26)
```

---

## 5. Test Data & Expected Results

Use the following verified test cases to check every language feature, error recovery path, and CLI exit code.

### Test Case 1: Full-Feature Valid Program (File Input)

Save as `test_prog.src`:
```text
# Sample program
fn add(a: int, b: int) -> int {
    return a + b;
}

fn greet(name) {
    print name;
}

let x: int := 10;
let y := 2 + 3 * 4;
let z := x |> add(5) |> double;

if x >= 10 and not false {
    x := x - 1;
} else if x = 0 {
    return;
} else {
    print "a\"b\\c";
}

while x > 0 {
    x := x - 1;
}
```

Run:
```bash
./src/lexer test_prog.src
```

Expected Output (`exit 0`):
```text
Program (7 statements)
├── FnDecl add(a: int, b: int) -> int (2:1)
│   └── Block (1 stmt) (2:31)
│       └── ReturnStmt (3:5)
│           └── Binary (+) (3:14)
│               ├── Ident a (3:12)
│               └── Ident b (3:16)
├── FnDecl greet(name) (6:1)
│   └── Block (1 stmt) (6:16)
│       └── PrintStmt (7:5)
│           └── Ident name (7:11)
├── LetStmt x: int (10:1)
│   └── Int 10 (10:15)
├── LetStmt y (11:1)
│   └── Binary (+) (11:12)
│       ├── Int 2 (11:10)
│       └── Binary (*) (11:16)
│           ├── Int 3 (11:14)
│           └── Int 4 (11:18)
├── LetStmt z (12:1)
│   └── Pipe (|>) (12:22)
│       ├── Pipe (|>) (12:12)
│       │   ├── Ident x (12:10)
│       │   └── Call (1 arg) (12:18)
│       │       ├── Ident add (12:15)
│       │       └── Int 5 (12:19)
│       └── Ident double (12:25)
├── IfStmt (14:1)
│   ├── Binary (and) (14:12)
│   │   ├── Binary (>=) (14:6)
│   │   │   ├── Ident x (14:4)
│   │   │   └── Int 10 (14:9)
│   │   └── Unary (not) (14:16)
│   │       └── Bool false (14:20)
│   ├── Block (1 stmt) (14:26)
│   │   └── ExprStmt (15:5)
│   │       └── Assign x := (15:7)
│   │           └── Binary (-) (15:12)
│   │               ├── Ident x (15:10)
│   │               └── Int 1 (15:14)
│   └── IfStmt (16:8)
│       ├── Binary (=) (16:13)
│       │   ├── Ident x (16:11)
│       │   └── Int 0 (16:15)
│       ├── Block (1 stmt) (16:17)
│       │   └── ReturnStmt (17:5)
│       └── Block (1 stmt) (18:8)
│           └── PrintStmt (19:5)
│               └── String "a\"b\\c" (19:11)
└── WhileStmt (22:1)
    ├── Binary (>) (22:9)
    │   ├── Ident x (22:7)
    │   └── Int 0 (22:11)
    └── Block (1 stmt) (22:13)
        └── ExprStmt (23:5)
            └── Assign x := (23:7)
                └── Binary (-) (23:12)
                    ├── Ident x (23:10)
                    └── Int 1 (23:14)
```

### Test Case 2: Empty Input (`stdin`)
```bash
printf '' | ./src/lexer
```
Expected Output (`exit 0`):
```text
Program (0 statements)
```

### Test Case 3: Syntax & Lex Error Recovery
Input (missing identifier in `let`, non-identifier LHS in `:=`, missing parameter type after `:`, and unterminated string ending with `\` before newline):
```bash
printf 'let := 1;\n1 := 2;\nfn bad(a: ) { return "unterm\\\n' | ./src/lexer
```
Expected `stderr` (`exit 65`):
```text
[1:5] Parse error at ':=': Expected variable name
[2:3] Parse error at ':=': Invalid assignment target
[3:11] Parse error at ')': Expected parameter type after ':'
[3:22] Lex error: Unterminated string
```

### Test Case 4: File I/O & CLI Usage Errors
| Scenario | Command | Expected `stderr` | Exit Code |
| :--- | :--- | :--- | :--- |
| Missing file | `./src/lexer missing.src` | `Could not open 'missing.src': No such file or directory` | `74` |
| Directory path | `./src/lexer /tmp` | `Error reading '/tmp': Is a directory` | `74` |
| Too many arguments | `./src/lexer a b` | `Usage: ./src/lexer [file]` | `64` |

### Automated Memory & Sanitizer Check
To verify there are zero compiler warnings, undefined behaviors, or memory leaks across both valid and invalid inputs:
```bash
cc -std=c17 -Wall -Wextra -Werror -Wmissing-prototypes -Wstrict-prototypes \
  -fsanitize=address,undefined -g -Iinclude \
  src/main.c src/lexer.c src/ast.c src/parser.c -o /tmp/mycompiler_asan && \
/tmp/mycompiler_asan test_prog.src && \
printf 'let := 1;\n1 := 2;\n' | /tmp/mycompiler_asan ; echo "err_exit=$?" && \
rm -f /tmp/mycompiler_asan
```

---

## 6. Improvements Needed in the Current Codebase

These are concrete gaps and edge cases in the current implementation worth addressing before or alongside later compiler stages:

1. **String Escape Decoding (`src/lexer.c`, `src/parser.c`)**
   - Currently, `TOK_STRING` captures the raw slice including the surrounding quotes (e.g. `"ok"`), and `parse_primary` duplicates it verbatim.
   - **Improvement**: Strip outer quotes and unescape `\n`, `\t`, `\r`, `\"`, `\\` (reporting an error on unknown escape sequences) when building `EXPR_STRING`.
2. **Numeric Literal Validation (`src/lexer.c`, `src/parser.c`)**
   - `parse_primary` calls `strtoll` and `strtod` without checking `errno == ERANGE` for integer/float overflow.
   - `scan_number` does not flag invalid adjacent characters like `123abc` (currently lexed as `TOK_INT` followed by `TOK_IDENT`).
   - **Improvement**: Check `ERANGE` on numeric conversions and decide whether alphanumeric suffixes on numbers should be lex errors.
3. **Embedded NUL Bytes in Input (`src/main.c`, `src/lexer.c`)**
   - `Lexer` relies on `*lx->current == '\0'` to detect EOF. If a file contains a `'\0'` byte mid-file, lexing stops silently at that byte.
   - **Improvement**: Pass `source_len` from `read_stream` into `lexer_init(Lexer *lx, const char *source, size_t length)` and compare against `lx->end`.
4. **Richer Type Syntax (`src/parser.c`, `include/ast.h`)**
   - Optional `: Type` and `-> ReturnType` annotations currently accept only a single `TOK_IDENT`.
   - **Improvement**: Introduce a `TypeExpr` AST node if you plan to support arrays, pointers, generics, or function types (e.g. `[int]`, `fn(int) -> int`).
5. **Compound / Anonymous Functions & More Data Structures**
   - `fn` currently parses only as a top-level/block statement (`STMT_FN`). If you want first-class functions/lambdas (especially useful with `|>`), support anonymous `fn(...) { ... }` expressions.
   - **Improvement**: Consider adding arrays/lists, indexing (`a[i]`), or `for` / `break` / `continue` tokens to the lexer and parser as needed.
6. **Error Recovery & Diagnostic Quality (`src/parser.c`)**
   - `error_at` stops reporting further errors until `synchronize()` hits `;`, `}`, or a statement keyword. Inside expressions, a single typo suppresses later errors in the same statement.
   - `AST` printing caps branch guide tracking at `MAX_PRINT_DEPTH` (`1024`) and uses recursion, which assumes reasonable nesting depth.
   - **Improvement**: Add source-line snippet highlighting in diagnostics and iterative or depth-guarded traversal if untrusted deeply nested inputs are expected.
7. **Automated Testing & CMake Compatibility (`CMakeLists.txt`)**
   - There is no automated test suite yet.
   - `CMakeLists.txt` requires `VERSION 4.4` (generated by CLion), which fails on environments with older CMake (e.g., `4.2.3`).
   - **Improvement**: Add a `tests/` directory with unit/golden tests (and `enable_testing()` / `add_test()` in `CMakeLists.txt`), and consider lowering `cmake_minimum_required` to match your target toolchain (e.g., `3.20` or `4.0`).

---

## 7. Roadmap: Next Compiler Stages

1. **Semantic Analysis & Name Resolution**
   - Build a scoped symbol table (`enter_scope` / `leave_scope`) to detect undefined identifiers, duplicate declarations in the same scope, and invalid `return` statements outside functions.
2. **Type Checker (Gradual / Optional Typing)**
   - Validate `: Type` and `-> ReturnType` annotations where provided, check operand compatibility (`+`, `and`, `not`, conditions in `if`/`while`), and verify function call arity/types.
3. **Pipeline (`|>`) Desugaring / Lowering**
   - Define exact lowering semantics for `|>`:
     - `x |> f` -> `f(x)`
     - `x |> f(a, b)` -> `f(x, a, b)` (pipe LHS as first argument)
4. **Execution Backend**
   - Either implement a **tree-walking interpreter** directly over `Program` to execute programs right away, or lower the AST to **bytecode** (VM) or **C / LLVM IR / assembly** for compilation.
