# B-Minor frontend

Lexer, parser, AST-based highlighting, semantic analysis, and IntelliSense for B-Minor.

Compiler Design course project, Amirkabir University.

## Build

On Ubuntu, install `build-essential` and `cmake` if needed. The project requires
a C++17 compiler and CMake 3.16 or later. Run these commands from the project root.

```bash
cmake -S . -B build
cmake --build build
```

Binary: `build/bminor` (or `build/bminor.exe` on Windows).

If CMake fails on a non-ASCII path, use g++ directly:

```bash
g++ -std=c++17 -I include src/common/*.cpp src/lexer/*.cpp src/ast/*.cpp \
    src/parser/*.cpp src/highlight/*.cpp src/semantic/*.cpp src/cli/*.cpp -o build/bminor
```

## Run

```bash
./build/bminor lex tests/valid/factorial.bminor
./build/bminor parse tests/valid/factorial.bminor
./build/bminor highlight tests/valid/factorial.bminor --format=ansi
./build/bminor highlight tests/valid/factorial.bminor --format=html -o out.html
```

## Phase 2

```bash
./build/bminor check tests/valid/factorial.bminor
./build/bminor check tests/invalid/syntax_missing.bminor
./build/bminor complete tests/valid/factorial.bminor 5 26
./build/bminor hover tests/valid/factorial.bminor 5 18
```

These commands produce JSON. `check` reports lexical, syntax, and semantic
diagnostics and exits with status 1 on errors. Warnings and informational
messages alone give status 0. Completion and hover accept incomplete files.
Positions use one-based lines and byte columns. For completion, place the
cursor immediately after the prefix. For hover, point inside the identifier.

## Tests

```bash
(cd build && ctest --output-on-failure)
```

Or run `lexer_tests`, `parser_tests`, `highlight_tests`, and `semantic_tests` from the build folder.

Samples are under `tests/valid/` and `tests/invalid/`.

## Docs

- `docs/lexical-spec.md` — tokens, Maximal Munch, DFA notes
- `docs/grammar.md` — EBNF, FIRST/FOLLOW, precedence
- `docs/design.md` — design choices and defense Q&A
- `docs/semantics.md` — Phase 2 rules, query formats, and limitations

Check `[ASSUMPTION]` markers in the docs before the demo.
## Clean build

```bash
rm -rf build
cmake -S . -B build
cmake --build build
```
