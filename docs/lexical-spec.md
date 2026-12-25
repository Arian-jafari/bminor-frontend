# Minor-B Lexical Specification (Phase 1)

Token categories for the hand-written DFA in `src/lexer/lexer.cpp`.
Extra choices beyond the course PDF are marked **`[ASSUMPTION]`**.

## Token categories (regular expressions)

| Category | Token type(s) | Regular expression (conceptual) | Notes |
|---|---|---|---|
| Whitespace | *(discarded)* | `[ \t\n\r]+` | Positions still advance |
| Line comment | `COMMENT` | `//[^\n]*` | Kept for highlighting |
| Block comment | `COMMENT` | `/\*([^*]|\*+[^*/])*\*+/` | Unterminated → error + `INVALID` |
| Identifier | `IDENT` | `[A-Za-z_][A-Za-z0-9_]*` | Max length 256 `[ASSUMPTION: error if longer]` |
| Keyword | `KW_*` | exact words below | After maximal ident scan |
| Boolean literal | `BOOL` | `true\|false` | Reserved; highlighted as literals |
| Integer | `INT` | `[0-9]+` | Unary `-` is an operator, not part of the literal |
| String | `STRING` | `\"([^\"\\\n]|\\.)*\"` | See escapes |
| Character | `CHAR` | `'([^'\\\n]|\\.)'` | Exactly one char / one escape |
| Operators | `OP_*` / `ASSIGN` | see table | Maximal munch |
| Delimiters | braces, parens, … | `[{}\(\)\[\];,:] ` | |
| Invalid | `INVALID` | one unexpected char / bad literal | Analysis continues |
| EOF | `EOF` | empty | Always last |

### Keywords (PDF ب–۲)

`array`, `boolean`, `char`, `else`, `for`, `function`, `if`, `integer`,
`print`, `return`, `string`, `void`, `while`

`true` and `false` are reserved words in the PDF keyword list but are emitted
as `BOOL` so highlighting can color them as literals **`[ASSUMPTION]`**.

`while` is reserved but has **no** statement form in the PDF; the parser will
reject it as a statement later **`[ASSUMPTION]`**.

### Escapes **`[ASSUMPTION]`**

| Escape | Meaning |
|---|---|
| `\n` | newline (ASCII 10) |
| `\0` | NUL (ASCII 0) |
| `\t` | tab (ASCII 9) |
| `\\` | backslash |
| `\"` | double quote |
| `\'` | single quote |
| `\X` | character `X` for other printable `X` (PDF rule) |

### Operators (maximal munch)

`++` `--` `<=` `>=` `==` `!=` `&&` `||` then single-char
`+ - * / % ^ ! < > =` and delimiters `{ } ( ) [ ] ; , :`.

Comment starters `//` and `/*` are recognized **before** dividing by `/`.

## Maximal Munch

The scanner always takes the **longest** valid match from the current position.

Examples:

- `<=` → one token `OP_<=`, never `<` then `=`
- `++` → `OP_++`, not two `+`
- `//` → comment, not `/` then `/`
- `returnx` → one `IDENT` (`returnx`), not `KW_return` + `IDENT(x)`

## Keyword-before-Identifier (after longest scan)

Algorithm:

1. Scan the longest `[A-Za-z_][A-Za-z0-9_]*`.
2. Look the lexeme up in the keyword table.
3. If found → keyword / bool literal; else → identifier.

This is compatible with Maximal Munch: the *lexeme* is still longest; the
*type* is refined by a reserved-word table.

| Lexeme | Token |
|---|---|
| `return` | `KW_return` |
| `returnx` | `IDENT` |
| `if` | `KW_if` |
| `true` | `BOOL` |

## Error behavior (non-fatal)

| Situation | Action |
|---|---|
| Unknown character (e.g. `@`) | `INVALID`, diagnostic, continue |
| Unterminated `"` or `/*` | `INVALID`, diagnostic at start, continue |
| Empty `''` or multi-char `'ab'` | `INVALID`, diagnostic, continue |
| Invalid escape | `INVALID`, diagnostic, continue |
| Ident / string longer than 256 | `INVALID`, diagnostic **`[ASSUMPTION]`** |

The lexer never crashes and never loops forever: every path advances `pos_` or
reaches EOF.

## From regex to DFA (conceptual pipeline)

1. **Regex → NFA (Thompson):** each construct (`·`, `|`, `*`) builds a small
   ε-NFA; concatenation / alternation / star glue them with ε-edges.
2. **NFA → DFA (subset construction):** each DFA state is a set of NFA states;
   transition on character `c` is the ε-closure of the move on `c`.
3. **Minimize (Hopcroft):** merge indistinguishable accepting/non-accepting
   partitions until stable.
4. **Implement:** our C++ lexer is that minimized DFA written by hand as
   explicit branches / loops (no `std::regex`).

### DFA sketches (accepting states marked ★)

**Identifier / keyword candidate**

```
  [A-Za-z_]      [A-Za-z0-9_]*
S0 ----------> S1★ ------------------> S1★
```

After accept, keyword table rewrites the type.

**Integer**

```
  [0-9]     [0-9]*
S0 ------> S1★ ------> S1★
```

**Multi-character operators (fragment)**

```
        '='
S0 -'<'-> S< -'='-> S<=★
           \-> (else accept '<')

S0 -'+'-> S+ -'+'-> S++★
           \-> (else accept '+')
```

Similar for `>`, `!`, `-`, `=`, `&`/`|` (require second `&`/`|`).

**String**

```
S0 -'"'-> Sbody --[^"\\\n]--> Sbody
              \-'\\'-> Sesc --any--> Sbody
              \-'"'-> Saccept★
              \-'\n'/EOF-> error
```

**Line / block comment**

```
S0 -'/'-> Sslash -'/'-> Sline --[^\n]--> Sline → accept at newline/EOF
                   \-'*'-> Sblock --'*''/'--> accept
                                    \-EOF--> error
```

## Implementation mapping

| Spec piece | Code |
|---|---|
| Token types | `include/lexer/token.hpp` |
| Keyword table | `src/lexer/keyword_table.cpp` |
| DFA scanner | `src/lexer/lexer.cpp` |
| Diagnostics | `include/common/diagnostics.hpp` |
