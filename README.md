<p align="center">
  <img src="assets/readme-banner.svg" alt="Mini PostScript Interpreter - a compact interpreter for a documented PostScript subset" width="100%">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/language-C99-00599C?logo=c" alt="Language: C99">
  <img src="https://img.shields.io/badge/status-in%20progress-orange" alt="Project status: In progress">
  <img src="https://img.shields.io/badge/scope-PostScript%20subset-informational" alt="Scope: PostScript subset">
</p>

A team project for Advanced Data Structures: a console-based interpreter for a
small, documented PostScript subset. The specification is in
`PostScript_Interpreter_SRS.docx`. This repository currently contains working
comparison and stack/output operator modules, but it is not yet a complete
PostScript interpreter.

## Current status

| Area | Owner | Operators / responsibility | Status |
| --- | --- | --- | --- |
| Arithmetic (SRS 5.2) | Hyoseok Oh | `add`, `sub`, `mul`, `div` | Reserved implementation section in `main.c` |
| Comparison (SRS 5.3) | Zulfiqar Ali | `eq`, `gt`, `lt` | Implemented with interactive CLI and tests |
| Stack and output (SRS 5.4) | Ghulam Muhammad | `pop`, `dup`, `exch`, `pstack`; stack support | Implemented with built-in tests; evaluator integration planned |
| Graphics (SRS 5.7) | Akhtamov Azimjon | `newpath`, `moveto`, `lineto`, `stroke`, `showpage` | Reserved implementation section in `main.c` |
| Shared integration | Team | Parser, dictionaries/scopes, control flow, evaluator, `.ps` files | Planned |

The comments in `main.c` use the same section format for each owner's
implementation area. Coordinate shared types, error codes, and function
interfaces before implementing or merging the reserved sections.

## Architecture

The diagram distinguishes the interactive comparison prototype and implemented
stack module from the full interpreter flow planned by the SRS. Stack operators
are currently exercised through the built-in tests because the shared evaluator
has not yet been implemented.

```mermaid
flowchart TD
    User[User] --> CLI[Console input]
    CLI --> Parser[Current comparison-line parser]
    Parser --> Values[Typed number or Boolean objects]
    Values --> Dispatch[Comparison operator handler]
    Dispatch --> Compare[execComparison: eq, gt, lt]
    Compare <--> Stack[Operand stack]
    Compare --> Result[Print true or false]
    Tests[Built-in tests] --> StackOps[execStack: pop, dup, exch, pstack]
    StackOps <--> Stack

    Source[Future interactive or .ps source] -. planned .-> Tokenizer[Tokenizer and procedure parser]
    Tokenizer -. planned .-> Evaluator[Evaluator and operator dispatch]
    Evaluator -. planned .-> Arithmetic[Arithmetic: Hyoseok]
    Evaluator -. planned .-> Comparison[Comparison: Ali]
    Evaluator -. planned .-> StackOutput[Stack and output: Ghulam]
    Evaluator -. planned .-> Graphics[Graphics trace: Akhtamov]
    Evaluator -. planned .-> Runtime[Dictionary, scope, and execution stacks]
```

## Build and run

### Windows PowerShell with MinGW-w64 GCC

Install a C compiler such as MinGW-w64 GCC and ensure `gcc` is available on
`PATH`. Open PowerShell or the VS Code terminal and change to the project
folder:

```powershell
cd "C:\Data Structures and Algorithm\Semester GWP"
```

Compile the C source using C99:

```powershell
gcc -std=c99 -Wall -Wextra -Wpedantic main.c -o interpreter.exe
```

Start the interactive program:

```powershell
.\interpreter.exe
```

Enter one comparison per line. Type `quit` or `exit` on its own line to stop:

```text
Enter '<number|Boolean> <eq|gt|lt> <number|Boolean>'. Type 'quit' to exit.
comparison> 2 lt 3
true
comparison> 4 gt 5
false
comparison> true eq false
false
comparison> quit
```

`eq` accepts two numbers or two Booleans of the same type. `gt` and `lt`
require two numbers. Invalid input and unsupported operators report an error
and return to the prompt.

Run the built-in comparison and stack self-tests instead of opening the prompt:

```powershell
.\interpreter.exe --test
```

The comparison tests cover numeric and Boolean equality, numeric ordering,
operand underflow, type mismatches, and the requirement that failed validation
does not consume operands. The stack tests cover successful and failed `pop`,
`dup`, and `exch` operations, full-stack protection, empty-stack `pstack`,
unknown operators, and preservation of operands after failed operations.

Some error messages are expected during `--test` because the test suites
deliberately execute invalid operations. A successful run finishes with:

```text
Comparison and stack self-tests passed.
```

The interactive prompt currently accepts comparisons only. Stack operators
cannot yet be entered interactively; they will become available when the shared
tokenizer and evaluator are implemented.

## Comparison interface

The comparison implementation exposes the shared-state interface:

```c
int execComparison(InterpreterState *state, const char *op);
```

PostScript stack order is `a b`, with `b` on top. On success, the handler
replaces both operands with a Boolean result. On failure, it returns `ERROR`,
sets `state->lastError`, reports the issue to standard error, and preserves
the operands.

## Stack and output interface

The stack implementation exposes these interfaces:

```c
int execStack(InterpreterState *state, const char *op);
void printStack(const InterpreterState *state);
```

`pop` removes the top operand, `dup` duplicates it, and `exch` swaps the top
two operands. `pstack` prints all operands from top to bottom without changing
the stack. The implementation checks for underflow, prevents `dup` from
exceeding the fixed stack capacity, and preserves the stack when validation
fails.

## Requirements and conventions

- The target language is a documented subset, not full PostScript.
- Numbers are stored as `double`; Boolean values have a distinct type.
- `begin` is intended to create an empty local dictionary and takes no operand.
- Graphics path operators are console trace/state simulation, not GUI
  rendering.
- Unsupported PostScript operators should produce a clear error.
- The complete project should share a tokenizer/evaluator between console and
  `.ps` source input when those modules are implemented.

