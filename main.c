#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "graphics.h"

/* =========================================================================
 * Shared runtime types and limits
 * ========================================================================= */

#define MAX_OPERAND_STACK 100
#define MAX_TOKEN_LENGTH 256
#define MAX_PROC_LENGTH 4096
#define MAX_INPUT_LINE_LENGTH 512

typedef enum {
    TYPE_NUM,
    TYPE_BOOL,
    TYPE_LITERAL,
    TYPE_NAME,
    TYPE_PROC
} ObjType;

typedef union {
    double numVal;
    bool boolVal;
    char strVal[MAX_TOKEN_LENGTH];
    char procBody[MAX_PROC_LENGTH];
} ObjectData;

typedef struct {
    ObjType type;
    ObjectData data;
} Object;

typedef struct {
    Object items[MAX_OPERAND_STACK];
    int top;
} OperandStack;

typedef enum {
    OK = 0,
    ERROR = -1,
    ERR_STACK_UNDERFLOW = -2,
    ERR_TYPE_MISMATCH = -3,
    ERR_UNKNOWN_OPERATOR = -4,
    ERR_INVALID_STATE = -5,
    ERR_INPUT_LIMIT = -6,
    ERR_WINDOW = -7,
    ERR_INVALID_COORDINATE = -8
} ErrorCode;

typedef struct {
    OperandStack operandStack;
    int lastError;
    GraphicsState graphics;
} InterpreterState;

static Object makeNumber(double value)
{
    Object result;
    result.type = TYPE_NUM;
    result.data.numVal = value;
    return result;
}

static Object makeBoolean(bool value)
{
    Object result;
    result.type = TYPE_BOOL;
    result.data.boolVal = value;
    return result;
}

static int pushOperand(InterpreterState *state, Object value)
{
    if (state == NULL || state->operandStack.top < -1 ||
        state->operandStack.top >= MAX_OPERAND_STACK) {
        return ERROR;
    }
    if (state->operandStack.top + 1 >= MAX_OPERAND_STACK) {
        return ERROR;
    }

    state->operandStack.items[++state->operandStack.top] = value;
    return OK;
}

static int fail(InterpreterState *state, int errorCode, const char *message)
{
    if (state != NULL) {
        state->lastError = errorCode;
    }
    fprintf(stderr, "Comparison error: %s\n", message);
    return ERROR;
}

/* =========================================================================
 * TEAM MEMBER: Zulfiqar Ali
 * SRS section: 5.3 - Comparison operators
 * Operators: eq, gt, lt
 * ========================================================================= */

/*
 * Execute a comparison using the top two operand-stack values.
 * The right operand is on top. Validation happens before either operand
 * is changed, so errors leave the operand stack untouched.
 */
int execComparison(InterpreterState *state, const char *op)
{
    bool isEq;
    bool isGt;
    bool isLt;
    int top;
    const Object *left;
    const Object *right;
    bool result;

    if (state == NULL || op == NULL) {
        return fail(state, ERR_INVALID_STATE,
                    "null interpreter state or operator");
    }

    isEq = strcmp(op, "eq") == 0;
    isGt = strcmp(op, "gt") == 0;
    isLt = strcmp(op, "lt") == 0;
    if (!isEq && !isGt && !isLt) {
        return fail(state, ERR_UNKNOWN_OPERATOR,
                    "expected eq, gt, or lt");
    }

    top = state->operandStack.top;
    if (top < -1 || top >= MAX_OPERAND_STACK) {
        return fail(state, ERR_INVALID_STATE,
                    "operand stack index is out of bounds");
    }
    if (top < 1) {
        return fail(state, ERR_STACK_UNDERFLOW,
                    "operator requires two operands");
    }

    left = &state->operandStack.items[top - 1];
    right = &state->operandStack.items[top];
    result = false;

    if (isEq) {
        if (left->type != right->type) {
            return fail(state, ERR_TYPE_MISMATCH,
                        "eq requires matching number or Boolean types");
        }
        if (left->type == TYPE_NUM) {
            result = left->data.numVal == right->data.numVal;
        } else if (left->type == TYPE_BOOL) {
            result = left->data.boolVal == right->data.boolVal;
        } else {
            return fail(state, ERR_TYPE_MISMATCH,
                        "eq supports numbers and Booleans only");
        }
    } else {
        if (left->type != TYPE_NUM || right->type != TYPE_NUM) {
            return fail(state, ERR_TYPE_MISMATCH,
                        "gt and lt require two numbers");
        }
        if (isGt) {
            result = left->data.numVal > right->data.numVal;
        } else {
            result = left->data.numVal < right->data.numVal;
        }
    }

    state->operandStack.items[top - 1] = makeBoolean(result);
    state->operandStack.top = top - 1;
    state->lastError = OK;
    return OK;
}

/* =========================================================================
 * TEAM MEMBER: Hyoseok Oh
 * SRS section: 5.2 - Arithmetic operators
 * Operators: add, sub, mul, div
 * TODO: Implement execArithmetic(InterpreterState *state, const char *op).
 * Add the implementation in this section using the shared types above.
 * ========================================================================= */


/* =========================================================================
 * TEAM MEMBER: Ghulam Muhammad
 * SRS section: 5.4 - Stack and output operators
 * Operators: pop, dup, exch, pstack
 * TODO: Implement execStack(InterpreterState *state, const char *op) and
 * printStack(const InterpreterState *state). Add execution-stack support
 * alongside these functions when integrating the evaluator.
 * ========================================================================= */


/* =========================================================================
 * TEAM MEMBER: Akhtamov Azimjon
 * SRS section: 5.7 - Graphics path operators
 * Operators: newpath, moveto, lineto, stroke, showpage
 * Graphics logs go to the console; showpage opens a separate drawing window.
 * ========================================================================= */

static int graphicsFail(InterpreterState *state, int code, const char *message)
{
    if (state != NULL) {
        state->lastError = code;
    }
    fflush(stdout);
    fprintf(stderr, "Graphics error: %s\n", message);
    return ERROR;
}

/* Initialize graphics with {0}. Retain stroked geometry for the viewer.
 * As in SDD 5.7, lineto without a point starts a subpath, stroke consumes
 * the path, and showpage opens the viewer without clearing the state.
 */
int execGraphics(InterpreterState *state, const char *op)
{
    bool isMove;
    bool isLine;
    int top;

    if (state == NULL || op == NULL) {
        return graphicsFail(state, ERR_INVALID_STATE,
                            "null interpreter state or operator");
    }
    isMove = strcmp(op, "moveto") == 0;
    isLine = strcmp(op, "lineto") == 0;
    if (!isMove && !isLine && strcmp(op, "newpath") != 0 &&
        strcmp(op, "stroke") != 0 && strcmp(op, "showpage") != 0) {
        return graphicsFail(state, ERR_UNKNOWN_OPERATOR,
                            "expected newpath, moveto, lineto, stroke, or showpage");
    }

    top = state->operandStack.top;
    if (top < -1 || top >= MAX_OPERAND_STACK) {
        return graphicsFail(state, ERR_INVALID_STATE,
                            "operand stack index is out of bounds");
    }
    if (isMove || isLine) {
        const Object *x;
        const Object *y;
        if (top < 1) {
            return graphicsFail(state, ERR_STACK_UNDERFLOW,
                                "moveto/lineto require two operands");
        }
        x = &state->operandStack.items[top - 1];
        y = &state->operandStack.items[top];
        if (x->type != TYPE_NUM || y->type != TYPE_NUM) {
            return graphicsFail(state, ERR_TYPE_MISMATCH,
                                "moveto/lineto require numeric coordinates");
        }
        if (!isfinite(x->data.numVal) || !isfinite(y->data.numVal)) {
            return graphicsFail(state, ERR_INVALID_COORDINATE,
                                "coordinates must be finite numbers");
        }
        if (state->graphics.pointCount >= MAX_PAGE_POINTS) {
            return graphicsFail(state, ERR_INPUT_LIMIT,
                                "page drawing point limit exceeded");
        }
        state->graphics.points[state->graphics.pointCount++] =
            (GraphicsPoint){x->data.numVal, y->data.numVal,
                            isMove || !state->graphics.hasPoint};
        state->graphics.x = x->data.numVal;
        state->graphics.y = y->data.numVal;
        state->graphics.hasPoint = true;
        state->operandStack.top = top - 2;
        printf("[Graphics] %s (%.2f, %.2f)\n", op,
               state->graphics.x, state->graphics.y);
    } else {
        if (strcmp(op, "newpath") == 0) {
            /* Discard only the pending path; keep previous strokes. */
            state->graphics.pointCount = state->graphics.paintedCount;
        } else if (strcmp(op, "stroke") == 0) {
            state->graphics.paintedCount = state->graphics.pointCount;
        }
        if (strcmp(op, "showpage") != 0) {
            state->graphics.hasPoint = false;
            state->graphics.x = 0;
            state->graphics.y = 0;
        }
        printf("[Graphics] %s\n", op);
        if (strcmp(op, "showpage") == 0) {
            fflush(stdout);
            if (viewerShow(&state->graphics) != OK) {
                return graphicsFail(state, ERR_WINDOW,
                                    "could not open graphics viewer");
            }
        }
    }
    state->lastError = OK;
    return OK;
}


/* =========================================================================
 * Shared follow-up: parser, dictionaries/scopes, control flow, and evaluator
 * ========================================================================= */

static bool parseNumber(const char *token, double *value)
{
    char *end;
    double parsed;

    errno = 0;
    parsed = strtod(token, &end);
    if (token == end || *end != '\0' || errno == ERANGE) {
        return false;
    }

    *value = parsed;
    return true;
}

static bool parseComparisonOperand(const char *token, Object *value)
{
    double number;

    if (strcmp(token, "true") == 0) {
        *value = makeBoolean(true);
        return true;
    }
    if (strcmp(token, "false") == 0) {
        *value = makeBoolean(false);
        return true;
    }
    if (!parseNumber(token, &number)) {
        return false;
    }

    *value = makeNumber(number);
    return true;
}

static void printTop(const InterpreterState *state)
{
    const Object *value =
        &state->operandStack.items[state->operandStack.top];

    if (value->type == TYPE_BOOL) {
        printf("%s\n", value->data.boolVal ? "true" : "false");
    } else if (value->type == TYPE_NUM) {
        printf("%g\n", value->data.numVal);
    }
}

static bool runComparisonTests(void)
{
    typedef struct {
        const char *op;
        Object left;
        Object right;
        bool expected;
    } ComparisonCase;

    const ComparisonCase cases[] = {
        {"eq", {TYPE_NUM, {.numVal = 4.0}}, {TYPE_NUM, {.numVal = 4.0}}, true},
        {"eq", {TYPE_NUM, {.numVal = 4.0}}, {TYPE_NUM, {.numVal = 5.0}}, false},
        {"eq", {TYPE_BOOL, {.boolVal = true}}, {TYPE_BOOL, {.boolVal = true}}, true},
        {"eq", {TYPE_BOOL, {.boolVal = true}}, {TYPE_BOOL, {.boolVal = false}}, false},
        {"gt", {TYPE_NUM, {.numVal = 3.0}}, {TYPE_NUM, {.numVal = 2.0}}, true},
        {"gt", {TYPE_NUM, {.numVal = 2.0}}, {TYPE_NUM, {.numVal = 3.0}}, false},
        {"lt", {TYPE_NUM, {.numVal = 2.0}}, {TYPE_NUM, {.numVal = 3.0}}, true},
        {"lt", {TYPE_NUM, {.numVal = 3.0}}, {TYPE_NUM, {.numVal = 2.0}}, false}
    };

    InterpreterState state;
    size_t i;

    state.operandStack.top = -1;
    state.lastError = OK;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        state.operandStack.top = -1;
        state.lastError = OK;
        if (pushOperand(&state, cases[i].left) != OK ||
            pushOperand(&state, cases[i].right) != OK ||
            execComparison(&state, cases[i].op) != OK ||
            state.operandStack.top != 0 ||
            state.operandStack.items[0].type != TYPE_BOOL ||
            state.operandStack.items[0].data.boolVal != cases[i].expected) {
            return false;
        }
    }

    state.operandStack.top = -1;
    state.lastError = OK;
    if (execComparison(&state, "eq") != ERROR ||
        state.lastError != ERR_STACK_UNDERFLOW ||
        state.operandStack.top != -1) {
        return false;
    }

    state.operandStack.top = -1;
    if (pushOperand(&state, makeNumber(1.0)) != OK ||
        pushOperand(&state, makeBoolean(true)) != OK ||
        execComparison(&state, "gt") != ERROR ||
        state.lastError != ERR_TYPE_MISMATCH ||
        state.operandStack.top != 1 ||
        state.operandStack.items[0].type != TYPE_NUM ||
        state.operandStack.items[0].data.numVal != 1.0 ||
        state.operandStack.items[1].type != TYPE_BOOL ||
        !state.operandStack.items[1].data.boolVal) {
        return false;
    }

    state.operandStack.top = -1;
    if (pushOperand(&state, makeNumber(1.0)) != OK ||
        pushOperand(&state, makeBoolean(true)) != OK ||
        execComparison(&state, "eq") != ERROR ||
        state.lastError != ERR_TYPE_MISMATCH ||
        state.operandStack.top != 1) {
        return false;
    }

    return true;
}

/* A graphics-only demonstration prompt until the shared evaluator is ready.
 * Stack and current point persist across input lines. On an error, skip the
 * remaining line; earlier successful tokens remain applied.
 */
static int runGraphicsInteractive(void)
{
    static InterpreterState state;
    char line[MAX_INPUT_LINE_LENGTH];

    state.operandStack.top = -1;
    printf("Enter numbers and graphics operators in PostScript order. "
           "Type 'quit' to exit.\n");
    for (;;) {
        char *token;
        size_t length;
        printf("graphics> ");
        fflush(stdout);
        if (fgets(line, sizeof(line), stdin) == NULL) {
            break;
        }
        length = strlen(line);
        if (length > 0 && line[length - 1] != '\n' && !feof(stdin)) {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) {
                /* Discard an overlong line before executing any of it. */
            }
            fprintf(stderr, "Input error: line exceeds %d characters.\n",
                    MAX_INPUT_LINE_LENGTH - 1);
            continue;
        }
        /* PostScript comments continue through the end of the line. */
        token = strchr(line, '%');
        if (token != NULL) {
            *token = '\0';
        }
        token = strtok(line, " \t\r\n");
        if (token != NULL && (strcmp(token, "quit") == 0 ||
                              strcmp(token, "exit") == 0)) {
            if (strtok(NULL, " \t\r\n") == NULL) {
                break;
            }
            fprintf(stderr, "Input error: quit/exit must be entered alone.\n");
            continue;
        }
        while (token != NULL) {
            Object value;
            if (parseComparisonOperand(token, &value)) {
                if (pushOperand(&state, value) != OK) {
                    fprintf(stderr, "Graphics error: operand stack is full.\n");
                    break;
                }
            } else if (execGraphics(&state, token) != OK) {
                break;
            }
            token = strtok(NULL, " \t\r\n");
        }
    }
    return ferror(stdin) ? 1 : 0;
}

static int runInteractive(void)
{
    InterpreterState state;
    char line[MAX_INPUT_LINE_LENGTH];

    state.operandStack.top = -1;
    state.lastError = OK;
    printf("Enter '<number|Boolean> <eq|gt|lt> <number|Boolean>'. "
           "Type 'quit' to exit.\n");

    for (;;) {
        char *leftToken;
        char *op;
        char *rightToken;
        char *extra;
        Object leftValue;
        Object rightValue;
        size_t length;

        printf("comparison> ");
        fflush(stdout);
        if (fgets(line, sizeof(line), stdin) == NULL) {
            break;
        }

        length = strlen(line);
        if (length > 0 && line[length - 1] != '\n' && !feof(stdin)) {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) {
                /* Discard the remainder of this overlong input line. */
            }
            fprintf(stderr, "Input error: line exceeds %d characters.\n",
                    MAX_INPUT_LINE_LENGTH - 1);
            continue;
        }

        leftToken = strtok(line, " \t\r\n");
        if (leftToken == NULL) {
            continue;
        }
        if (strcmp(leftToken, "quit") == 0 ||
            strcmp(leftToken, "exit") == 0) {
            if (strtok(NULL, " \t\r\n") == NULL) {
                break;
            }
            fprintf(stderr, "Input error: quit/exit must be entered alone.\n");
            continue;
        }

        op = strtok(NULL, " \t\r\n");
        rightToken = strtok(NULL, " \t\r\n");
        extra = strtok(NULL, " \t\r\n");
        if (op == NULL || rightToken == NULL || extra != NULL) {
            fprintf(stderr,
                    "Input error: expected '<number|Boolean> "
                    "<eq|gt|lt> <number|Boolean>'.\n");
            continue;
        }
        if (!parseComparisonOperand(leftToken, &leftValue) ||
            !parseComparisonOperand(rightToken, &rightValue)) {
            fprintf(stderr,
                    "Input error: operands must be valid numbers or Booleans.\n");
            continue;
        }

        state.operandStack.top = -1;
        state.lastError = OK;
        if (pushOperand(&state, leftValue) != OK ||
            pushOperand(&state, rightValue) != OK) {
            fprintf(stderr, "Input error: could not push comparison operands.\n");
            continue;
        }

        if (execComparison(&state, op) == OK) {
            printTop(&state);
        }
    }

    return 0;
}

int main(int argc, char *argv[])
{
    if (argc == 2 && strcmp(argv[1], "--graphics") == 0) {
        return runGraphicsInteractive();
    }
    if (argc == 2 && strcmp(argv[1], "--test") == 0) {
        if (!runComparisonTests()) {
            fprintf(stderr, "Comparison self-tests failed.\n");
            return 1;
        }
        printf("Comparison self-tests passed.\n");
        return 0;
    }
    if (argc != 1) {
        fprintf(stderr, "Usage: %s [--test|--graphics]\n", argv[0]);
        return 1;
    }

    return runInteractive();
}
