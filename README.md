# Lexical Analyzer Generator

A lexical analyzer generator written in C++17. You provide a spec file defining token patterns as regular expressions; the tool compiles those patterns into a minimized DFA and uses it to tokenize arbitrary input text.

This is the same core pipeline used by tools like `flex` — implemented from scratch.

---

## Quick Start

```bash
make
./lexer spec.lex input.txt
```

---

## Building

**Requirements:** g++ or clang++ with C++17 support.

```bash
make          # build the lexer binary
make clean    # remove build artifacts
make test     # run the test suite in tests/
make asan     # build with AddressSanitizer + UBSan for debugging
```

---

## Spec File Format

The spec file defines your token types, one per line, between `%%` delimiters.

```
%%
TOKEN_NAME   regex_pattern
TOKEN_NAME   regex_pattern
%%
```

**Rules:**
- Token names must be valid identifiers (`[a-zA-Z_][a-zA-Z0-9_]*`)
- One token rule per line
- When two patterns match the same string at the same position, the **first-declared rule wins** (declaration-order priority)
- Ties between equal-length matches are broken by declaration order — put keywords before identifiers

**Example:**
```
%%
IF       if
ELSE     else
IDENT    [a-zA-Z_][a-zA-Z0-9_]*
NUMBER   [0-9]+
PLUS     \+
MINUS    \-
ASSIGN   =
WS       [ \t\n]+
%%
```

---

## Supported Regex Operators

| Syntax | Meaning |
|---|---|
| `abc` | Literal characters |
| `a\|b` | Alternation — matches `a` or `b` |
| `a*` | Kleene star — zero or more `a` |
| `a+` | One or more `a` |
| `a?` | Zero or one `a` |
| `(expr)` | Grouping |
| `[a-z]` | Character class — any char in range |
| `[abc]` | Character class — any of these chars |
| `[^abc]` | Negated class — any char NOT in this set |
| `.` | Any character except newline |
| `\n` `\t` `\r` | Newline, tab, carriage return |
| `\\` | Literal backslash |
| `\+` `\*` `\(` etc. | Escaped metacharacter — treated as literal |

Operator precedence (highest to lowest): postfix quantifiers → concatenation → alternation.

---

## Output Format

Each matched token is printed on its own line:

```
LINE:TOKEN_TYPE "lexeme"
```

- `LINE` — 1-indexed line number where the token starts
- `TOKEN_TYPE` — the name from your spec file, or `ERROR` for unrecognized characters
- `lexeme` — the exact matched text

**Example output for `if x = 42`:**
```
1:IF "if"
1:WS " "
1:IDENT "x"
1:WS " "
1:ASSIGN "="
1:WS " "
1:NUMBER "42"
```

**Unrecognized characters** emit an `ERROR` token and scanning continues — the lexer does not stop on bad input:
```
1:ERROR "@"
```

---

## Usage Examples

**Basic arithmetic tokenizer:**
```
%%
NUMBER  [0-9]+
IDENT   [a-zA-Z_][a-zA-Z0-9_]*
PLUS    \+
MINUS   \-
STAR    \*
SLASH   \/
LPAREN  \(
RPAREN  \)
WS      [ \t\n]+
%%
```

```bash
echo "x = (1 + 2) * 3" > input.txt
./lexer arith.lex input.txt
```

**Keyword disambiguation (declare keywords before identifiers):**
```
%%
IF      if
WHILE   while
IDENT   [a-zA-Z_][a-zA-Z0-9_]*
WS      [ \t\n]+
%%
```
`if` → `IF`, `iffy` → `IDENT` (longest match wins, then priority breaks ties).

---

## Error Handling

| Situation | Behavior |
|---|---|
| Wrong number of arguments | Prints usage and exits 1 |
| File not found | Prints error message and exits 1 |
| Missing `%%` delimiter | `spec error (line N): ...` to stderr, exits 1 |
| Duplicate token name | `spec error (line N): duplicate token name '...'` exits 1 |
| Empty spec (no rules) | `spec error: spec contains no token rules`, exits 1 |
| Invalid regex (unmatched `(`) | `regex error at position N in '...': ...`, exits 1 |
| Unrecognized character in input | Emits `LINE:ERROR "char"` token, scanning continues |

---

## How It Works

The generator implements the classic compiler front-end pipeline:

### 1. Spec File Lexer & Parser
Reads the `.lex` spec file and produces an ordered list of `(name, regex, priority)` token rules. Built as a hand-written recursive-descent parser with a stateful tokenizer.

### 2. Regex → NFA (Thompson's Construction)
Each regex is compiled into a Non-deterministic Finite Automaton using Thompson's Construction — a recursive algorithm that builds NFA fragments for each operator and wires them together:

- **Char:** two states connected by a labeled edge
- **Concat:** connect accept of `n1` to start of `n2` via ε
- **Union:** new start with ε-edges to both; both accepts ε-edge to new accept
- **Star:** new start/accept; loop from inner accept back to inner start

All per-token NFAs are combined into one master NFA via ε-transitions from a shared start state. Each NFA's accept state is tagged with its token name and declaration-order priority.

### 3. NFA → DFA (Subset Construction)
The NFA is converted to a Deterministic Finite Automaton using the Subset Construction algorithm (also called the Powerset Construction):

- Each DFA state represents a *set* of NFA states
- Starting from ε-closure of the NFA start, compute transitions for every input character
- New DFA states are created for previously-unseen NFA state subsets
- A DFA state is accepting if any NFA state in its subset is accepting; the highest-priority (lowest declaration index) token type wins

### 4. DFA Minimization (Hopcroft's Algorithm)
The DFA is minimized to the fewest possible states using Hopcroft's partition-refinement algorithm:

- **Initial partition:** one group per unique token type for accepting states; one group for all non-accepting states
- **Refinement:** iteratively split any group whose members have differing transition signatures (i.e., they transition to different groups on some character)
- Repeat until stable, then rebuild the DFA using one representative state per group

This reduces both memory usage and tokenization overhead.

### 5. Table-Driven Simulation
The final DFA is a 2D transition table: `int transitions[state][char]`. The scanner runs the **maximal munch** (longest match) rule:

- Start at DFA start state
- Read characters one at a time, following transitions
- Track the last accepting state reached and the position in the input
- When a dead transition is hit, return the token at the last accepting position
- Push back any characters consumed past that point

---

## Project Structure

```
lexer           — compiled binary
main.cc         — entry point; wires the full pipeline
inputbuf.h/cc   — character-level file reader with pushback and line tracking
lexer.h/cc      — spec-file tokenizer (produces PERCENT_PERCENT, IDENTIFIER, REGEX tokens)
parser.h/cc     — spec-file parser; produces ordered list of TokenRules
nfa.h/cc        — NFAState, NFA fragments, Thompson's construction, regex parser
dfa.h/cc        — DFAState, subset construction, Hopcroft's minimization
scanner.h/cc    — table-driven lexer simulator; produces the output token stream
Makefile        — build system
tests/          — sample spec files, inputs, and expected outputs
```

---

## Limitations

- Input characters must be 7-bit ASCII (0–127). Characters outside this range produce `ERROR` tokens.
- Patterns that can match the empty string (e.g., `a?`, `a*` at the top level) will cause an infinite loop in the scanner. Write patterns that always consume at least one character.
- No support for counted repetition (`{n,m}`), named character classes (`[:alpha:]`), or back-references.
