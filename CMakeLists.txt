cmake_minimum_required(VERSION 4.4)
project(MyCompiler C)

set(CMAKE_C_STANDARD 17)

add_executable(MyCompiler src/main.c
        src/lexer.c
        src/ast.c
        src/parser.c)
target_include_directories(MyCompiler PRIVATE include)
