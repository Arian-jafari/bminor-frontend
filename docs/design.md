# Design Notes (Phase 1)

Short notes for the oral defense.

## Modules

| Module | Role |
|---|---|
| `common` | `Location` and `Diagnostics` |
| `lexer` | Hand-written DFA → tokens |
| `ast` | Tree nodes + `dump_ast` |
| `parser` | Recursive descent → AST |
| `highlight` | AST-based colors → ANSI / HTML |
| `cli` | `lex` / `parse` / `highlight` |

C++17 + CMake only. No external libraries.

## Why these choices

- DFA by hand, not `std::regex` — Maximal Munch and `//` vs `/` are clear in code.
- Scan a full identifier, then check the keyword table (`return` vs `returnx`).
- Keep comments as tokens for highlighting; the parser skips them.
- `unique_ptr` AST + Visitor — simple ownership and easy dump.
- `type_annotation` stays empty in phase 1.
- Panic-mode: skip to `;`, `}`, or statement keywords (`if`, `for`, …).
- Missing `)` before `{`: report error and continue as if `)` was there.
- Highlighter walks the AST so function names/callees differ from variables.

## Colors

| Kind | ANSI | HTML class |
|---|---|---|
| Keyword | bold blue | `kw` |
| Type | cyan | `type` |
| Function | yellow | `fn` |
| Variable | white | `var` |
| Int/Bool | orange | `lit` |
| String/Char | green | `str` |
| Operator | gray | `op` |
| Comment | dim | `cmt` |
| Error | red underline | `err` |

Gaps between tokens are copied from the source by offset, so stripping
ANSI/HTML gives back the original text.

## Likely defense questions

**Why is `-1` two tokens?**  
Numbers are `[0-9]+`. Minus is always an operator.

**How do you get one token for `<=`?**  
After `<`, peek for `=` (Maximal Munch).

**Is the grammar LL(1)?**  
Almost. One LL(2) spot: `IDENT` followed by `:` means a declaration.

**dangling-else?**  
`else` binds to the nearest `if` (same as C).

**Infinite loop in recovery?**  
`synchronize` always consumes at least one token, or hits EOF.

**Function vs variable in highlight?**  
Walk the AST: `FuncDecl` / `CallExpr` → Function; params/vars → Variable.

**Why is `while` a keyword with no while-statement?**  
PDF lists it as reserved but says the language has no while loop.

**What is `type_annotation`?**  
Placeholder for a later semantic phase. Empty for now.
