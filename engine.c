/*---------------------------------------------------------------------------------------
  File: engine.c
  Main Functions: Interpreter Lifecycle (Init/Destroy), Standard Error Name Mapping,
                  16 Built-In Operator + quit + Boolean Registration, Streaming
                  Execution Engine (evalToken / runLine), Stop-on-Error Script Runner,
                  and REPL
  Course: Advanced Data Structures (Prof. Lee Jong Yun)
  Authors: Team Integration (Hyoseok Oh, Zulfiqar Ali, Ghulam Muhammad, Akhtamov Azimjon)
  Date: December 7, 2026
  Included functions: setError()           [static]
                      opQuit()             [static]
                      registerBuiltins()   [static]
                      initInterpreter()
                      destroyInterpreter()
                      psErrorName()
                      evalToken()          [static]
                      runLine()
                      reportError()        [static]
                      skipUtf8Bom()        [static]
                      readLine()           [static]
                      runStream()
                      showPage()           [static]
                      clearDisplayedPage() [static]
                      runFile()
                      runInteractive()
  @Copyright by Chungbuk National University School of Computer Science
---------------------------------------------------------------------------------------*/

#include "interpreter.h"

typedef struct {
    const char *name;
    OperatorFn  fn;
} BuiltinDef;

/*---------------------------------------------------------------------------------------
  Interface: static int setError(InterpreterState *state, int code,
                                 const char *offending)
  Function:  Record an error code and its offending text in one place.
  Parameters:
    - [in,out] state     : Active interpreter state.
    - [in]     code      : ErrorCode to store in lastError.
    - [in]     offending : Text reported as OffendingCommand.
  Return:    Always ERROR (-1), so callers can write "return setError(...)".
---------------------------------------------------------------------------------------*/
static int setError(InterpreterState *state, int code, const char *offending) {
    state->lastError = code;
    snprintf(state->offendingCommand, sizeof(state->offendingCommand), "%s", offending);
    return ERROR;
}

/*---------------------------------------------------------------------------------------
  Interface: static int opQuit(InterpreterState *state)
  Function:  Execute PostScript 'quit': end the job (file) or the session (prompt)
             normally. Tokens after it are not executed.
  Parameters:
    - [in] state : Active interpreter state (unused).
  Return:    Always QUIT (1), which runLine() and runStream() pass up unchanged.
---------------------------------------------------------------------------------------*/
static int opQuit(InterpreterState *state) {
    (void)state;
    return QUIT;
}

/*---------------------------------------------------------------------------------------
  Interface: static int registerBuiltins(InterpreterState *state)
  Function:  Populate state->systemDict with the 16 team built-in TYPE_OPERATOR
             functions, the interpreter control operator quit, and 2 Boolean
             constants (true, false).
  Parameters:
    - [in,out] state : InterpreterState whose systemDict receives built-in entries.
  Return:    OK (0) on success; ERROR (-1) if any dictInsert fails (out of memory).
  Pre/Post:  Pre: systemDict initialized via dictInit().
---------------------------------------------------------------------------------------*/
static int registerBuiltins(InterpreterState *state) {
    static const BuiltinDef kBuiltins[] = {
        { "add",      opAdd      },
        { "sub",      opSub      },
        { "mul",      opMul      },
        { "div",      opDiv      },
        { "eq",       opEq       },
        { "gt",       opGt       },
        { "lt",       opLt       },
        { "pop",      opPop      },
        { "dup",      opDup      },
        { "exch",     opExch     },
        { "pstack",   opPstack   },
        { "newpath",  opNewPath  },
        { "moveto",   opMoveTo   },
        { "lineto",   opLineTo   },
        { "stroke",   opStroke   },
        { "showpage", opShowPage }
    };
    size_t i;

    for (i = 0; i < sizeof(kBuiltins) / sizeof(kBuiltins[0]); ++i) {
        if (dictInsert(&state->systemDict, kBuiltins[i].name,
                       makeOperator(kBuiltins[i].fn)) != OK) {
            return ERROR;
        }
    }
    if (dictInsert(&state->systemDict, "quit", makeOperator(opQuit)) != OK ||
        dictInsert(&state->systemDict, "true", makeBoolean(true)) != OK ||
        dictInsert(&state->systemDict, "false", makeBoolean(false)) != OK) {
        return ERROR;
    }
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int initInterpreter(InterpreterState *state)
  Function:  Set the initial state: empty OperandStack, empty stroke buffer,
             initialized systemDict holding the 16 operators + quit + true/false.
  Parameters:
    - [out] state : Pointer to InterpreterState instance to initialize.
  Return:    OK (0) on success; ERROR (-1) with lastError = ERR_ALLOC (VMerror) if
             builtin registration runs out of memory.
  Pre/Post:  On failure, partially allocated dictionary nodes are released.
             Only fields with a meaningful start value are set; the large vertex
             array, lastError, and offendingCommand are written before they are read.
---------------------------------------------------------------------------------------*/
int initInterpreter(InterpreterState *state) {
    state->operandStack.top      = -1;
    state->graphics.pointCount   = 0;
    state->graphics.paintedCount = 0;
    state->graphics.pageShown    = false;
    dictInit(&state->systemDict);

    if (registerBuiltins(state) != OK) {
        destroyInterpreter(state);
        return setError(state, ERR_ALLOC, "--nostringval--");
    }
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: void destroyInterpreter(InterpreterState *state)
  Function:  Free all dynamic dictionary nodes in systemDict.
  Parameters:
    - [in,out] state : Pointer to InterpreterState instance to tear down.
  Return:    None (void).
---------------------------------------------------------------------------------------*/
void destroyInterpreter(InterpreterState *state) {
    dictFree(&state->systemDict);
}

/*---------------------------------------------------------------------------------------
  Interface: const char *psErrorName(int errorCode)
  Function:  Map an internal ErrorCode to its standard PostScript error name
             (PostScript Language Reference, 3rd ed., errordict).
  Parameters:
    - [in] errorCode : ErrorCode enum integer value.
  Return:    Immutable ASCII error name such as "stackunderflow" or "undefined".
---------------------------------------------------------------------------------------*/
const char *psErrorName(int errorCode) {
    switch (errorCode) {
    case ERR_STACK_UNDERFLOW:  return "stackunderflow";
    case ERR_STACK_OVERFLOW:   return "stackoverflow";
    case ERR_TYPE_MISMATCH:    return "typecheck";
    case ERR_DIV_ZERO:
    case ERR_UNDEFINED_RESULT: return "undefinedresult";
    case ERR_UNKNOWN_OPERATOR: return "undefined";
    case ERR_INPUT_LIMIT:      return "limitcheck";
    case ERR_SYNTAX:           return "syntaxerror";
    case ERR_ALLOC:            return "VMerror";
    case ERR_NO_CURRENT_POINT: return "nocurrentpoint";
    case ERR_FILE_IO:
    case ERR_WINDOW:           return "ioerror";
    default:                   return "unregistered";
    }
}

/*---------------------------------------------------------------------------------------
  Interface: static int evalToken(InterpreterState *state, const Object *tok)
  Function:  Evaluate one parsed token: push a number or literal; look a name up in
             systemDict and call its operator or push its constant (true/false).
  Parameters:
    - [in,out] state : Active interpreter state.
    - [in]     tok   : Parsed token Object to evaluate.
  Return:    OK (0) on success; QUIT (1) from quit; ERROR (-1) with lastError and
             offendingCommand set and the operand stack left as the failing operator
             found it.
---------------------------------------------------------------------------------------*/
static int evalToken(InterpreterState *state, const Object *tok) {
    Object bound;
    int    rc;

    if (tok->type != TYPE_NAME) {
        rc = pushOperand(state, *tok);                  /* 숫자, 리터럴 */
    } else if (dictLookup(&state->systemDict, tok->data.strVal, &bound) != OK) {
        state->lastError = ERR_UNKNOWN_OPERATOR;        /* 사전에 없는 이름 */
        rc = ERROR;
    } else if (bound.type == TYPE_OPERATOR) {
        rc = bound.data.opFn(state);                    /* 연산자 실행 */
    } else {
        rc = pushOperand(state, bound);                 /* true / false */
    }

    if (rc == ERROR) {
        formatObject(tok, state->offendingCommand, sizeof(state->offendingCommand));
    }
    return rc;
}

/*---------------------------------------------------------------------------------------
  Interface: int runLine(InterpreterState *state, const char *line)
  Function:  Stream tokens directly from line via nextToken() into evalToken().
  Parameters:
    - [in,out] state : Persistent InterpreterState across lines.
    - [in]     line  : NUL-terminated PostScript source line.
  Return:    OK (0) on success (including blank/comment lines); QUIT (1) when quit
             runs (the rest of the line is skipped); ERROR (-1) at the first lexical
             or runtime error. Tokens before it have already run.
  Pre/Post:  Callers (runStream / runInteractive) report the error once.
---------------------------------------------------------------------------------------*/
int runLine(InterpreterState *state, const char *line) {
    Object tok;
    int    pos = 0;
    int    status;

    while ((status = nextToken(line, &pos, &tok)) == TOKEN_OK) {
        int rc = evalToken(state, &tok);

        if (rc != OK) {
            return rc;                  /* ERROR, 또는 quit이 돌려준 QUIT */
        }
    }
    if (status == TOKEN_END) {
        return OK;
    }
    return setError(state, status, tok.data.strVal);   /* 렉서 오류 */
}

/*---------------------------------------------------------------------------------------
  Interface: static void reportError(const InterpreterState *state, int lineNo)
  Function:  Print the error in the Adobe PostScript printer format
             "%%[ Error: <name>; OffendingCommand: <token> ]%%" on stderr.
  Parameters:
    - [in] state  : Interpreter state holding lastError and offendingCommand.
    - [in] lineNo : Script line number (> 0 in file mode, 0 in interactive mode).
  Return:    None (void).
  Pre/Post:  stdout is flushed first so pstack output and errors stay in order
             (stderr is unbuffered).
---------------------------------------------------------------------------------------*/
static void reportError(const InterpreterState *state, int lineNo) {
    fflush(stdout);
    if (lineNo > 0) {
        fprintf(stderr, "%%%%[ Error: %s; OffendingCommand: %s; Line: %d ]%%%%\n",
                psErrorName(state->lastError), state->offendingCommand, lineNo);
    } else {
        fprintf(stderr, "%%%%[ Error: %s; OffendingCommand: %s ]%%%%\n",
                psErrorName(state->lastError), state->offendingCommand);
    }
}

/*---------------------------------------------------------------------------------------
  Interface: static const char *skipUtf8Bom(const char *line)
  Function:  Skip a UTF-8 byte order mark (EF BB BF) that Windows Notepad writes at the
             start of a file, so the first token parses normally.
  Parameters:
    - [in] line : First line read from a script file or redirected stdin.
  Return:    Pointer just past the BOM, or line itself when there is no BOM.
---------------------------------------------------------------------------------------*/
static const char *skipUtf8Bom(const char *line) {
    if ((unsigned char)line[0] == 0xEF &&
        (unsigned char)line[1] == 0xBB &&
        (unsigned char)line[2] == 0xBF) {
        return line + 3;
    }
    return line;
}

/*---------------------------------------------------------------------------------------
  Interface: static int readLine(FILE *fp, char *buf, int size)
  Function:  Read one source line (supporting LF, CR, and CRLF line endings) into buf
             without the line terminator. A NUL byte is stored as a space, because NUL
             is a whitespace character in PostScript. A line that does not fit is
             skipped to its end, so the next call starts on the next line.
  Parameters:
    - [in]  fp   : Open input stream.
    - [out] buf  : Receives the NUL-terminated line.
    - [in]  size : Capacity of buf, including the terminating NUL.
  Return:    OK (0) when a line was read; ERR_INPUT_LIMIT when the line is longer
             than size - 1 characters; EOF when the input ended before any character.
---------------------------------------------------------------------------------------*/
static int readLine(FILE *fp, char *buf, int size) {
    int  ch;
    int  len      = 0;
    bool overflow = false;

    while ((ch = getc(fp)) != EOF && ch != '\n' && ch != '\r') {
        if (len < size - 1) {
            buf[len++] = (ch == '\0') ? ' ' : (char)ch;
        } else {
            overflow = true;
        }
    }
    if (ch == '\r') {
        int next = getc(fp);
        if (next != '\n') {
            ungetc(next, fp);   /* C99: ungetc(EOF, fp)은 no-op */
        }
    }
    if (overflow) {
        return ERR_INPUT_LIMIT;
    }
    buf[len] = '\0';
    return (ch == EOF && len == 0) ? EOF : OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int runStream(InterpreterState *state, FILE *fp, int *lineNo)
  Function:  Execute a PostScript program line by line from an open stream. Like a
             PostScript printer, the job stops at the first error (the rest of the
             file is ignored) or at quit.
  Parameters:
    - [in,out] state  : Initialized interpreter state that runs the program.
    - [in]     fp     : Open binary stream positioned at the program start.
    - [out]    lineNo : Number of the line being run; on ERROR, the failing line.
  Return:    OK (0) when every line runs; QUIT (1) when quit ends the job; ERROR (-1)
             at the first error, with state->lastError and state->offendingCommand
             describing it.
  Pre/Post:  Pre: fp is opened in binary mode ("rb") so that CR/LF/CRLF and 0x1A
             reach readLine() unchanged.
             Lines longer than MAX_INPUT_LINE_LENGTH - 1 characters raise limitcheck.
---------------------------------------------------------------------------------------*/
int runStream(InterpreterState *state, FILE *fp, int *lineNo) {
    char line[MAX_INPUT_LINE_LENGTH];   /* 511자 + NUL */
    int  rc;

    *lineNo = 0;
    while ((rc = readLine(fp, line, (int)sizeof(line))) != EOF) {
        ++(*lineNo);
        if (rc == OK) {
            rc = runLine(state, (*lineNo == 1) ? skipUtf8Bom(line) : line);
        } else {
            rc = setError(state, rc, "--nostringval--");   /* 줄 길이 초과 */
        }
        if (rc != OK) {
            return rc;                  /* ERROR 또는 QUIT: 작업 종료 */
        }
    }
    if (ferror(fp)) {
        return setError(state, ERR_FILE_IO, "--nostringval--");
    }
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: static int showPage(InterpreterState *state)
  Function:  Open the single-page viewer on the rendered stroke buffer and report
             ioerror if the viewer window cannot be created.
  Parameters:
    - [in,out] state : Interpreter state holding the stroke buffer.
  Return:    OK (0) after the viewer closes; ERROR (-1) after reporting the failure.
---------------------------------------------------------------------------------------*/
static int showPage(InterpreterState *state) {
    if (viewerShow(&state->graphics) != OK) {
        setError(state, ERR_WINDOW, "showpage");
        reportError(state, 0);
        return ERROR;
    }
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: static void clearDisplayedPage(GraphicsState *g)
  Function:  Discard already-displayed stroked vertices in interactive mode after
             showpage + viewer close, shifting any unstroked pending path to index 0
             so MAX_PAGE_POINTS applies per displayed sheet rather than per session.
  Parameters:
    - [in,out] g : Graphics state holding the stroke buffer.
  Return:    None (void).
---------------------------------------------------------------------------------------*/
static void clearDisplayedPage(GraphicsState *g) {
    int i;

    for (i = g->paintedCount; i < g->pointCount; ++i) {
        g->points[i - g->paintedCount] = g->points[i];
    }
    g->pointCount  -= g->paintedCount;
    g->paintedCount = 0;
    g->pageShown    = false;
}

/*---------------------------------------------------------------------------------------
  Interface: int runFile(const char *path)
  Function:  Run a PostScript (.ps) file as one job. On the first error print the
             standard error line and "Flushing: rest of job" and stop; quit ends the
             job normally. After the job, open the single-page viewer once if
             showpage was executed.
  Parameters:
    - [in] path : Path to the .ps script file.
  Return:    OK (0) when the job succeeds or ends with quit; ERROR (-1) on any error,
             so main() returns exit code 1.
  Pre/Post:  Always releases dictionary allocations via destroyInterpreter() before exit.
---------------------------------------------------------------------------------------*/
int runFile(const char *path) {
    InterpreterState state;
    /* 바이너리 모드: 줄바꿈(CR/LF/CRLF)은 readLine()이 직접 처리한다. 텍스트 모드("r")는
       Windows에서 CRLF를 미리 바꾸고 0x1A(Ctrl-Z)를 파일 끝으로 취급해 결과가 달라진다 */
    FILE            *fp = fopen(path, "rb");
    int              lineNo;
    int              status;

    if (fp == NULL) {
        fprintf(stderr, "%%%%[ Error: undefinedfilename; OffendingCommand: %s ]%%%%\n", path);
        return ERROR;
    }
    if (initInterpreter(&state) != OK) {
        fclose(fp);
        reportError(&state, 0);
        return ERROR;
    }

    status = runStream(&state, fp, &lineNo);
    fclose(fp);
    if (status == ERROR) {
        reportError(&state, lineNo);
        fprintf(stderr, "%%%%[ Flushing: rest of job (to end-of-file) will be ignored ]%%%%\n");
    }

    /* 오류나 quit 전에 showpage로 출력한 그림이 있으면 프린터처럼 그대로 표시 */
    if (state.graphics.pageShown && showPage(&state) != OK) {
        status = ERROR;
    }

    destroyInterpreter(&state);
    return (status == ERROR) ? ERROR : OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int runInteractive(void)
  Function:  Start the interactive PostScript prompt. The prompt shows the operand
             stack depth like Ghostscript ("PS>" when empty, "PS<3>" with 3 operands).
             An error is reported and control returns to the prompt with the operand
             stack preserved. After a line that ran showpage, the viewer shows the
             page and clears the displayed strokes for the next sheet.
             quit (anywhere in a line) or end of input ends the session.
  Parameters:
    - None (void).
  Return:    0 on clean exit (quit or EOF), or 1 if initialization or stdin fails.
  Pre/Post:  Releases all dictionary heap allocations via destroyInterpreter() on exit.
---------------------------------------------------------------------------------------*/
int runInteractive(void) {
    InterpreterState state;
    char             line[MAX_INPUT_LINE_LENGTH];   /* 511자 + NUL */
    bool             firstLine = true;
    int              rc;

    if (initInterpreter(&state) != OK) {
        reportError(&state, 0);
        return 1;
    }

    printf("Mini PostScript Interpreter (Stack + HashTable, 16 Operators, C99)\n");
    printf("Enter PostScript commands (e.g. '10 3 sub 2 mul 4 div pstack') "
           "or 'quit' to exit.\n");

    for (;;) {
        if (state.operandStack.top < 0) {
            printf("PS>");
        } else {
            printf("PS<%d>", state.operandStack.top + 1);
        }
        fflush(stdout);

        rc = readLine(stdin, line, (int)sizeof(line));
        if (rc == EOF) {
            break;
        }
        if (rc == OK) {
            /* 입력을 파일에서 리디렉션한 경우 첫 줄의 UTF-8 BOM 제거 */
            rc = runLine(&state, firstLine ? skipUtf8Bom(line) : line);
        } else {
            rc = setError(&state, rc, "--nostringval--");   /* 줄 길이 초과 */
        }
        firstLine = false;

        if (rc == ERROR) {
            reportError(&state, 0);
        }
        if (state.graphics.pageShown) {
            showPage(&state);
            clearDisplayedPage(&state.graphics);
        }
        if (rc == QUIT) {
            break;
        }
    }

    destroyInterpreter(&state);
    return ferror(stdin) ? 1 : 0;
}
