<p align="center">
  <img src="assets/readme-banner.svg" alt="Mini PostScript Interpreter - a compact interpreter for a documented PostScript subset" width="100%">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/language-C99-00599C?logo=c" alt="Language: C99">
  <img src="https://img.shields.io/badge/status-in%20progress-orange" alt="Project status: In progress">
  <img src="https://img.shields.io/badge/scope-PostScript%20subset-informational" alt="Scope: PostScript subset">
</p>

A team project for Advanced Data Structures: a unified C99 interpreter for a
documented PostScript subset. The console prompt and `.ps` file runner use the
same parser, runtime state, operand stack, operator dictionary, and evaluator.
The graphics operators also provide a native Windows page viewer.

## Team contributions

| Member | SRS area | Integrated contribution |
| --- | --- | --- |
| Hyoseok Oh | 5.2 - Arithmetic | `add`, `sub`, `mul`, and `div`; numeric type checks, division-by-zero and non-finite result handling. |
| Zulfiqar Ali | 5.3 - Comparison | `eq`, `gt`, and `lt`; number, Boolean, and literal equality; numeric ordering. |
| Ghulam Muhammad | 5.4 - Stack and output | `pop`, `dup`, `exch`, and `pstack`; shared operand-stack operations and PostScript value formatting. |
| Akhtamov Azimjon | 5.7 - Graphics | `newpath`, `moveto`, `lineto`, `stroke`, and `showpage`; path-state management and a native Windows GDI viewer. |
| Team integration | Shared runtime | A streaming lexer/parser, separate-chaining system dictionary, operator dispatch/evaluator, REPL, `.ps` script runner, standardized errors, and integration self-tests. |

The complete implementation is also combined into
[unified_interpreter.c](./unified_interpreter.c), a single C translation unit
containing the shared runtime, all member operators, the evaluator, viewer,
tests, and command-line entry point. This is the canonical file used by the
build. The original per-member `.c` files remain for ownership and code-review
clarity; changes to the executable should be made in the unified file.

### Graphics implementation - Akhtamov Azimjon

The graphics module implements the SRS 5.7 path workflow:

- `newpath` discards the current un-stroked path while retaining previously
  stroked paths on the page.
- `moveto` starts a subpath and `lineto` adds a segment from the current point.
  Both consume two numeric coordinates; `lineto` without a current point reports
  `nocurrentpoint`.
- `stroke` commits the current path to the page's retained line list.
- `showpage` closes the current path and opens the Windows GDI viewer. The viewer
  draws committed paths on an A4-proportioned page using PostScript coordinates
  (origin at the lower left, measured in points); close the window or press
  Escape to return.
- The page buffer is capped at 4096 points. This subset renders stroked lines
  only; fills, colors, curves, and general PostScript graphics are not included.

The implementation is in [op_graphics.c](./op_graphics.c) and its viewer is in
[window.c](./window.c).

## Architecture

```mermaid
flowchart TD
    User[User] --> REPL[Interactive prompt]
    User --> File[.ps script]
    REPL --> Parser[Streaming lexer]
    File --> Parser
    Parser --> Evaluator[Shared evaluator]
    Evaluator --> Dictionary[Separate-chaining system dictionary]
    Dictionary --> Operators[16 built-in operators]
    Operators --> Stack[Shared operand stack]
    Operators --> Graphics[Graphics path state]
    Graphics --> Viewer[Windows page viewer on showpage]
    Evaluator --> Errors[PostScript-style errors]
```

## Build

Install MinGW-w64 GCC and ensure `gcc` is available on `PATH`. From the
repository folder, build the complete application:

```cmd
build.cmd
```

The build compiles the unified source into one `interpreter.exe`.

## Run

Start the interactive interpreter:

```cmd
.\interpreter.exe
```

Enter PostScript expressions at the `PS>` prompt. For example:

```text
PS> 10 3 sub 2 mul 4 div pstack pop
3.5
PS> true false eq pstack pop
false
PS> quit
```

Run a script file:

```cmd
.\interpreter.exe tests\demo.ps
```

`showpage` opens the Windows graphics viewer when a script or interactive
session has stroked paths. Close the window or press Escape to return. The
viewer displays the graphics subset as line paths on an A4-proportioned page.

Run the integrated self-test suite:

```cmd
.\interpreter.exe --test
```

The suite covers the shared stack and dictionary, all 16 operators, parser and
script execution, error handling, and graphics path state. To verify script
error behavior, run the intentionally failing example (it exits with status 1):

```cmd
.\interpreter.exe tests\error_demo.ps
```

## Supported subset and limits

- Arithmetic: `add`, `sub`, `mul`, `div`.
- Comparisons: `eq`, `gt`, `lt`.
- Stack/output: `pop`, `dup`, `exch`, `pstack`.
- Graphics: `newpath`, `moveto`, `lineto`, `stroke`, `showpage`.
- Boolean constants: `true`, `false`; `quit` stops the current session or job.
- Numbers use strict decimal syntax. Comments begin with `%`; `/name` pushes a
  literal name.
- Procedures, strings, user-defined dictionaries, control flow, and operators
  outside the list above are not implemented and report an error.
- Input lines are limited to 511 characters; the operand stack holds at most
  100 objects and each displayed page stores at most 4096 path points.

