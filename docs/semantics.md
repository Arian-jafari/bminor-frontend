# Phase 2 semantic analysis and IntelliSense

## Name resolution

The analyzer first records all global names and function signatures. It then
walks initializers and function bodies in source order. Each scope stores
its own names and a parent index. Lookup starts at the innermost scope and
checks the declaration offset before accepting a match. A function can call
itself and can call a later definition through a preceding prototype.

A function's parameters share the outermost body scope. A nested block or
loop introduces a child scope. A declaration in a loop initializer is
visible throughout the loop. Each unbraced control-flow body also has its
own scope. Redeclaration within one scope is an error. Hiding an earlier
declaration in an enclosing scope produces a warning.

Compatible prototypes and a single definition share one symbol. Parameter
names may differ. The first declaration supplies the hover location.
The table maps identifier offsets to symbol IDs and records all references,
including writes. Reads set the symbol's used flag. A variable that is
never read receives an informational diagnostic.

## Type rules

Every expression receives a type annotation. The unknown type `?` lets the
analyzer continue after an error and suppress dependent type diagnostics.

| Expression | Required operands | Result |
| --- | --- | --- |
| Arithmetic, unary minus | integer | integer |
| Postfix increment and decrement | assignable integer | integer |
| Logical operators | boolean | boolean |
| Ordering comparisons | integer | boolean |
| Equality and inequality | matching scalar types | boolean |
| Assignment | variable or indexed element and matching scalar value | target type |
| Array indexing | array and integer index | element type |
| Function call | matching argument count and types | declared return type |

Conditions require boolean values. Return statements must match the declared
result. A void function may use a bare return. Print accepts scalar values.
Array sizes require integer expressions. Initializer elements must match the
element type. Array arguments match by element type. Array lengths and bounds
are outside the current checks. The grammar supports one-dimensional arrays.

## Initialization

Parameters start initialized. The analyzer tracks successful initializers
and assignments in each function. After an if statement, a value counts as
initialized when every path reaching the next statement initializes it.
The analysis assumes a loop may
execute zero times and a short-circuit expression may skip its right operand.
Reads before initialization produce warnings. An array initializer covers
the whole array. A write to a literal index initializes that element only.
For computed indices the analyzer requires whole-array initialization.
It does not infer effects across calls or prove that every path returns.

## CLI queries

All three commands write JSON to standard output. Lines and byte columns
start at 1. A cursor can sit immediately after the final byte of a line.

- `check FILE` produces an array of diagnostics with `severity`, `message`,
  `file`, `line`, `column`, and `length`. Length is measured in bytes.
  A missing token at end of file has a zero-length range.
- `hover FILE LINE COLUMN` returns the bound symbol's name, kind, type,
  signature, and declaration location. It returns JSON `null` outside a
  resolved name.
- `complete FILE LINE COLUMN` returns an array of objects with `name`,
  `kind`, and `type`. A function suggestion includes its signature.

Completion uses the recovered AST's scope ranges and the token stream up
to the cursor. It filters by case-sensitive prefix and orders names by
scope proximity, then alphabetically. In argument lists it uses the active
parameter type, including the result type of callable suggestions. A
delimiter stack tracks nested calls. Type positions offer language keywords.
The engine uses exact prefix matching and does not infer the result of a
partially written compound expression.

## Verification

Run `ctest --test-dir build --output-on-failure`. The semantic suite covers
scope exit, shadowing, references, prototypes, operator rules, array
access, calls, diagnostics, initialization, and completion at incomplete EOF.
