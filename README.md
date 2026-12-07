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
comparison, stack/output, and graphics operator modules. Arithmetic and shared
evaluator integration are still planned.

## Current status

| Area | Owner | Operators / responsibility | Status |
| --- | --- | --- | --- |
| Arithmetic (SRS 5.2) | Hyoseok Oh | `add`, `sub`, `mul`, `div` | Reserved implementation section in `main.c` |
| Comparison (SRS 5.3) | Zulfiqar Ali | `eq`, `gt`, `lt` | Implemented with interactive CLI and tests |
| Stack and output (SRS 5.4) | Ghulam Muhammad | `pop`, `dup`, `exch`, `pstack`; stack support | Implemented with built-in tests; evaluator integration planned |
| Graphics (SRS 5.7) | Akhtamov Azimjon | `newpath`, `moveto`, `lineto`, `stroke`, `showpage` | Implemented with console traces, separate Windows drawing viewer, and tests |
| Shared integration | Team | Parser, dictionaries/scopes, control flow, evaluator, `.ps` files | Planned |

The comments in `main.c` use the same section format for each owner's
implementation area. Graphics adds a `GraphicsState` member to the shared
`InterpreterState`; initialize it to zero when creating a graphics session.
`graphics.h` defines the retained page geometry; `window.c` owns the Win32 viewer.
Coordinate shared types, error codes, and function interfaces when merging
the remaining sections.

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
gcc -std=c99 -Wall -Wextra -Wpedantic -Werror main.c window.c -o interpreter.exe -lgdi32 -luser32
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

## Graphics interface and demo (Akhtamov Azimjon)

```c
int execGraphics(InterpreterState *state, const char *op);
```

Start the graphics demonstration prompt after building:

```powershell
.\interpreter.exe --graphics
```

In **CMD**, from the repository directory, you can also run:

```cmd
build.cmd
interpreter.exe --graphics
```

Close a previously running interpreter before rebuilding its executable.

Enter PostScript operand order (`x y operator`). Multiple operators can share
a line, and operands and the current point persist across lines:

```text
graphics> newpath
[Graphics] newpath
graphics> 100 100 moveto 300 300 lineto stroke showpage
[Graphics] moveto (100.00, 100.00)
[Graphics] lineto (300.00, 300.00)
[Graphics] stroke
[Graphics] showpage
graphics> quit
```

| Operator | Stack effect | Graphics behavior |
| --- | --- | --- |
| `newpath` | unchanged | Discards the current path and clears the current point |
| `moveto` | `x y` consumed | Starts a subpath at `(x, y)` |
| `lineto` | `x y` consumed | Extends to `(x, y)`; starts a subpath if no point exists |
| `stroke` | unchanged | Commits the path to the drawing and clears the current point; an empty path is valid |
| `showpage` | unchanged | Opens a separate drawing window and keeps graphics state |

On Windows, `showpage` opens an A4 portrait page with the stroked lines.
PostScript coordinates start at the bottom left: x grows right and y grows
upwards. The page scales when the window is resized. Close the drawing window
to return to the graphics prompt. Another `showpage` reopens the retained
drawing, including any strokes added since the previous preview. `newpath`
discards only an unfinished path; previous strokes remain. Use `stroke` before
`showpage` to make a path visible.

A visible rectangle for a demo:

```text
newpath 100 100 moveto 400 100 lineto 400 400 lineto 100 400 lineto 100 100 lineto stroke showpage
```

The handler returns `OK` on success and clears `lastError`. It validates
operand count and numeric types before consuming coordinates. Errors return
`ERROR`, set `lastError`, and preserve operands and graphics state. Invalid
pointers, stack indices, and unsupported operators are rejected. Diagnostics
go to stderr; successful `[Graphics]` traces go to stdout with coordinates
formatted to two decimal places. Non-finite coordinates are rejected. The
page holds up to `MAX_PAGE_POINTS` (4096) points; reaching the limit fails
before consuming operands or changing geometry. A viewer creation failure
sets `ERR_WINDOW`, preserving the page and operands.

The prompt accepts numbers, Booleans (to demonstrate type errors), the five
graphics operators, `%` comments, and `quit`/`exit` alone. An error skips the
rest of that line; earlier successful tokens remain applied. This is a demo
prompt; the shared evaluator and `.ps` file argument support are still planned.

### Design document review and scope

Reviewed against `PostScript_Interpreter_SDD_EN.docx`, especially sections
1.3 (validate before mutation), 3.1/3.2 (objects and operand stack), 3.8
(path state), 5.7 (graphics algorithms), and 7.2/8.2 (interfaces and checks).
The five assigned operators follow its stack effects and console formats.
`lineto` without a current point and the state-preserving `showpage` follow
the project's documented semantics.

Following the team's clarification that graphics need a separate window,
this contribution includes retained geometry and a Win32 GDI drawing viewer.
The five assigned operators remain the scope; `fill` is not implemented.
For this interactive prototype, `showpage` opens the viewer immediately;
the SDD describes opening a combined results viewer at program exit. Terminal
results remain in the terminal, and only the drawing appears in this window.
The repository's existing error codes are preserved and extended for drawing
capacity, invalid coordinates, and viewer errors. The SDD's shared `object.h`,
positive error category values, combined result lines, and `page*` APIs remain
future integration work.

The default native viewer requires Windows and links only built-in system
libraries. For automated tests or console-only use on other systems, build
with `-DGRAPHICS_HEADLESS` (no GUI libraries needed):

```sh
gcc -std=c99 -Wall -Wextra -Wpedantic -Werror -DGRAPHICS_HEADLESS main.c window.c -o interpreter
```

The window creation, painting, and message loop follow the
[Microsoft Win32 window pattern](https://learn.microsoft.com/en-us/windows/win32/learnwin32/your-first-windows-program).

### Verification

With GCC and Python available, run:

```powershell
python tests/run_tests.py
```

The runner builds in a temporary directory using C99 and
`-Wall -Wextra -Wpedantic -Werror`. Tests cover exact graphics traces,
coordinate order, path resets, `showpage` preservation, empty/full stacks,
all nonnumeric object tags in either coordinate position, error atomicity,
invalid arguments, prompt recovery, retained strokes, drawing capacity, and
the existing comparison behavior. On Windows it additionally builds the
native viewer and checks offscreen GDI pixels, coordinate direction, subpath
separation, pending-path visibility, clipping, resizing, and a hidden window's
lifecycle. Automated handler tests use `GRAPHICS_HEADLESS`, so no manual
window dismissal is required. Manually run the rectangle above to check
the visible window and return to the terminal after closing it.

## Requirements and conventions

- The target language is a documented subset, not full PostScript.
- Numbers are stored as `double`; Boolean values have a distinct type.
- `begin` is intended to create an empty local dictionary and takes no operand.
- Graphics path operators print console traces and retain stroked paths for
  a separate Windows viewer opened by `showpage`.
- Unsupported PostScript operators should produce a clear error.
- The complete project should share a tokenizer/evaluator between console and
  `.ps` source input when those modules are implemented.

