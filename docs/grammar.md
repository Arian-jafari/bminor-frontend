# Minor-B Grammar (Phase 1)

Simple EBNF for the recursive-descent parser. Assumptions are marked
**`[ASSUMPTION]`**.

## Token names used below

`IDENT`, `INT`, `STRING`, `CHAR`, `BOOL`, keywords (`function`, `if`, …),
operators, and delimiters as produced by the lexer.

Comments are skipped by the parser (they stay in the token stream for
highlighting only).

---

## Full EBNF

```ebnf
program        ::= decl* EOF

decl           ::= IDENT ':' ( var_or_array_decl | function_decl )

var_or_array_decl ::=
                 type ( '=' expr )? ';'
               | 'array' '[' expr ']' type ( '=' array_init )? ';'

array_init     ::= '{' expr ( ',' expr )* '}'

function_decl  ::= 'function' type '(' param_list? ')' ( '=' block | ';' )

param_list     ::= param ( ',' param )*

param          ::= IDENT ':' param_type

param_type     ::= type
               | 'array' '[' ']' type          (* size omitted only in params *)

type           ::= 'integer' | 'boolean' | 'char' | 'string' | 'void'

block          ::= '{' stmt* '}'

stmt           ::= block
               | if_stmt
               | for_stmt
               | return_stmt
               | print_stmt
               | decl                          (* local declaration *)
               | expr_stmt

if_stmt        ::= 'if' '(' expr ')' stmt ( 'else' stmt )?

for_stmt       ::= 'for' '(' for_init? ';' expr? ';' for_update? ')' stmt

for_init       ::= IDENT ':' type ( '=' expr )?   (* simple local decl *)
               | expr

for_update     ::= expr

return_stmt    ::= 'return' expr? ';'

print_stmt     ::= 'print' expr ( ',' expr )* ';'

expr_stmt      ::= expr ';'

(* Expressions — left recursion already removed; precedence in parser *)
expr           ::= assignment

assignment     ::= logic_or ( '=' assignment )?     (* right-associative *)

logic_or       ::= logic_and ( '||' logic_and )*

logic_and      ::= comparison ( '&&' comparison )*

comparison     ::= term ( ( '==' | '!=' | '<' | '<=' | '>' | '>=' ) term )*

term           ::= factor ( ( '+' | '-' ) factor )*

factor          ::= unary ( ( '*' | '/' | '%' ) unary )*

unary          ::= ( '!' | '-' ) unary | power

power          ::= postfix ( '^' unary )?           (* right-associative *)

postfix        ::= primary postfix_op*

postfix_op     ::= '++' | '--' | '(' arg_list? ')' | '[' expr ']'

arg_list       ::= expr ( ',' expr )*

primary        ::= IDENT
               | INT | STRING | CHAR | BOOL
               | '(' expr ')'
```

### Notes / assumptions

- No `while` / `do` / `switch` statements (PDF). `while` is still a keyword.
- Nested function **definitions** are not allowed (PDF). Nested **calls** are fine.
- `array [] type` only in parameter types; global/local arrays need a size expr.
- Array initializer `{ ... }` is allowed for array declarations.
- `void` may appear as a function return type; using it as a variable type is
  accepted syntactically and left for later semantic phases **`[ASSUMPTION]`**.

---

## Removing left recursion

Binary operators were left-recursive in the natural math grammar, e.g.:

```text
term ::= term '+' factor | factor
```

That form is rewritten to a loop (iterative) in the EBNF above:

```text
term ::= factor ( ('+' | '-') factor )*
```

Right-associative operators use right recursion / right fold:

- assignment: `logic_or ( '=' assignment )?`
- power: `postfix ( '^' unary )?`

The parser implements the same idea with precedence climbing / nested functions.

---

## Precedence and associativity (low → high)

| Level | Operators | Associativity |
|---|---|---|
| 1 | `=` | right |
| 2 | `\|\|` | left |
| 3 | `&&` | left |
| 4 | `== != < <= > >=` | left |
| 5 | `+ -` | left |
| 6 | `* / %` | left |
| 7 | `^` | right |
| 8 | unary `-` `!` | right |
| 9 | postfix `++` `--` `[]` `()` | left |
| 10 | primary | — |

---

## dangling-else

```text
if (E1) if (E2) S1 else S2
```

The `else` binds to the **nearest** unmatched `if` (same rule as C).
In the parser, `parse_if` optionally consumes `else` immediately after the
then-branch, so the inner `if` takes the `else`.

---

## LL(1) / LL(2)

Most rules are LL(1): the next token chooses the alternative.

**One LL(2) point:** after seeing `IDENT`, we need a second token to tell
declaration from expression-statement:

| Lookahead | Decision |
|---|---|
| `IDENT` `:` | start of a declaration |
| `IDENT` anything else | start of an expression |

The parser uses a 2-token lookahead only for this case (and the similar case
inside `for` init). Everywhere else, one token is enough.

---

## FIRST / FOLLOW (important nonterminals)

Nullable nonterminals are marked ε.

### FIRST sets (summary)

| Nonterminal | FIRST |
|---|---|
| program | `IDENT`, EOF |
| decl | `IDENT` |
| type | `integer`, `boolean`, `char`, `string`, `void` |
| block | `{` |
| stmt | `{`, `if`, `for`, `return`, `print`, `IDENT`, literals, `(`, `-`, `!` |
| if_stmt | `if` |
| for_stmt | `for` |
| return_stmt | `return` |
| print_stmt | `print` |
| expr / assignment / … | `IDENT`, `INT`, `STRING`, `CHAR`, `BOOL`, `(`, `-`, `!` |
| param_list | `IDENT` |
| array_init | `{` |

### FOLLOW sets (summary)

| Nonterminal | FOLLOW |
|---|---|
| decl | `IDENT`, EOF, `}` (when local) |
| stmt | FIRST(stmt), `}` |
| expr | `;`, `,`, `)`, `]`, `}`, EOF (in sync), also `=` rhs end |
| type | `;`, `=`, `(`, `IDENT` (rare), `)` in params |
| block | `;` (after `function ... = block`), FOLLOW(stmt) |
| param | `,`, `)` |

### Conflict check

- `stmt`: alternatives have disjoint FIRST sets, except `IDENT` which is shared
  by local `decl` and `expr_stmt`. Resolved with **LL(2)** (`IDENT` + `:`).
- `if_stmt` optional `else`: no FIRST/FOLLOW conflict under the nearest-else rule;
  `else` is in FOLLOW of `stmt`, and we greedily shift `else` when present.
- Left-recursive forms were removed, so no hidden left-recursion conflicts.

---

## Synchronization points (parser recovery)

On error, skip tokens until one of:

`;`  `}`  `if`  `for`  `return`  `print`  EOF

Always consume at least one token (or reach EOF) to avoid infinite loops.
For a missing `)` before `{`, report the error and continue as if `)` were there
(expect-with-insertion).
