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
    ERR_INVALID_COORDINATE = -8,
    ERR_DIV_ZERO = -9,
    ERR_UNDEFINED_RESULT = -10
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
 * Adapted from Hyoseok Oh's op_arithmetic.c.
 * ========================================================================= */

static int arithmeticFail(InterpreterState *state, ErrorCode code,
                          const char *message)
{
    if (state != NULL) {
        state->lastError = code;
    }
    fprintf(stderr, "Arithmetic error: %s\n", message);
    return ERROR;
}

static bool isArithmeticOperator(const char *op)
{
    return strcmp(op, "add") == 0 || strcmp(op, "sub") == 0 ||
           strcmp(op, "mul") == 0 || strcmp(op, "div") == 0;
}

int execArithmetic(InterpreterState *state, const char *op)
{
    int top;
    const Object *left;
    const Object *right;
    double a, b, result;

    if (state == NULL || op == NULL) {
        return arithmeticFail(state, ERR_INVALID_STATE, "null state or operator");
    }
    if (!isArithmeticOperator(op)) {
        return arithmeticFail(state, ERR_UNKNOWN_OPERATOR, "expected add, sub, mul, or div");
    }
    top = state->operandStack.top;
    if (top < -1 || top >= MAX_OPERAND_STACK) {
        return arithmeticFail(state, ERR_INVALID_STATE, "invalid operand stack index");
    }
    if (top < 1) {
        return arithmeticFail(state, ERR_STACK_UNDERFLOW, "operator requires two operands");
    }

    left = &state->operandStack.items[top - 1];
    right = &state->operandStack.items[top];
    if (left->type != TYPE_NUM || right->type != TYPE_NUM) {
        return arithmeticFail(state, ERR_TYPE_MISMATCH, "operator requires two numbers");
    }
    a = left->data.numVal;
    b = right->data.numVal;

    if (strcmp(op, "add") == 0) {
        result = a + b;
    } else if (strcmp(op, "sub") == 0) {
        result = a - b;
    } else if (strcmp(op, "mul") == 0) {
        result = a * b;
    } else {
        if (b == 0.0) {
            return arithmeticFail(state, ERR_DIV_ZERO, "division by zero");
        }
        result = a / b;
    }
    if (!isfinite(result)) {
        return arithmeticFail(state, ERR_UNDEFINED_RESULT, "result is not finite");
    }

    state->operandStack.items[top - 1] = makeNumber(result);
    state->operandStack.top = top - 1;
    state->lastError = OK;
    return OK;
}


/* =========================================================================
 * TEAM MEMBER: Ghulam Muhammad
 * SRS section: 5.4 - Stack and output operators
 * Operators: pop, dup, exch, pstack
 * Add execution-stack support alongside these functions when integrating
 * the evaluator.
 * ========================================================================= */

static int failStack(InterpreterState *state, int errorCode,
                     const char *message)
{
    if (state != NULL) {
        state->lastError = errorCode;
    }
    fprintf(stderr, "Stack error: %s\n", message);
    return ERROR;
}

static void printObject(const Object *value)
{
    switch (value->type) {
    case TYPE_NUM:
        printf("%g\n", value->data.numVal);
        break;
    case TYPE_BOOL:
        printf("%s\n", value->data.boolVal ? "true" : "false");
        break;
    case TYPE_LITERAL:
        printf("/%s\n", value->data.strVal);
        break;
    case TYPE_NAME:
        printf("%s\n", value->data.strVal);
        break;
    case TYPE_PROC:
        printf("{%s}\n", value->data.procBody);
        break;
    default:
        printf("<unknown object>\n");
        break;
    }
}

void printStack(const InterpreterState *state)
{
    int i;

    if (state == NULL || state->operandStack.top < -1 ||
        state->operandStack.top >= MAX_OPERAND_STACK) {
        fprintf(stderr, "Stack error: invalid interpreter state.\n");
        return;
    }

    for (i = state->operandStack.top; i >= 0; --i) {
        printObject(&state->operandStack.items[i]);
    }
}

int execStack(InterpreterState *state, const char *op)
{
    int top;

    if (state == NULL || op == NULL) {
        return failStack(state, ERR_INVALID_STATE,
                         "null interpreter state or operator");
    }

    top = state->operandStack.top;
    if (top < -1 || top >= MAX_OPERAND_STACK) {
        return failStack(state, ERR_INVALID_STATE,
                         "operand stack index is out of bounds");
    }

    if (strcmp(op, "pop") == 0) {
        if (top < 0) {
            return failStack(state, ERR_STACK_UNDERFLOW,
                             "pop requires one operand");
        }
        state->operandStack.top = top - 1;
    } else if (strcmp(op, "dup") == 0) {
        if (top < 0) {
            return failStack(state, ERR_STACK_UNDERFLOW,
                             "dup requires one operand");
        }
        if (top + 1 >= MAX_OPERAND_STACK) {
            return failStack(state, ERR_INVALID_STATE,
                             "operand stack is full");
        }
        state->operandStack.items[top + 1] =
            state->operandStack.items[top];
        state->operandStack.top = top + 1;
    } else if (strcmp(op, "exch") == 0) {
        Object temporary;

        if (top < 1) {
            return failStack(state, ERR_STACK_UNDERFLOW,
                             "exch requires two operands");
        }
        temporary = state->operandStack.items[top];
        state->operandStack.items[top] =
            state->operandStack.items[top - 1];
        state->operandStack.items[top - 1] = temporary;
    } else if (strcmp(op, "pstack") == 0) {
        printStack(state);
    } else {
        return failStack(state, ERR_UNKNOWN_OPERATOR,
                         "expected pop, dup, exch, or pstack");
    }

    state->lastError = OK;
    return OK;
}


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

static bool runStackTests(void)
{
    InterpreterState state;
    int i;

    /* pop removes exactly the top operand. */
    state.operandStack.top = -1;
    state.lastError = OK;
    if (pushOperand(&state, makeNumber(10.0)) != OK ||
        pushOperand(&state, makeNumber(20.0)) != OK ||
        execStack(&state, "pop") != OK ||
        state.operandStack.top != 0 ||
        state.operandStack.items[0].type != TYPE_NUM ||
        state.operandStack.items[0].data.numVal != 10.0 ||
        state.lastError != OK) {
        return false;
    }

    /* pop on an empty stack fails without changing the stack. */
    state.operandStack.top = -1;
    state.lastError = OK;
    if (execStack(&state, "pop") != ERROR ||
        state.lastError != ERR_STACK_UNDERFLOW ||
        state.operandStack.top != -1) {
        return false;
    }

    /* dup copies both the type and value of the top operand. */
    state.operandStack.top = -1;
    state.lastError = OK;
    if (pushOperand(&state, makeBoolean(true)) != OK ||
        execStack(&state, "dup") != OK ||
        state.operandStack.top != 1 ||
        state.operandStack.items[0].type != TYPE_BOOL ||
        state.operandStack.items[1].type != TYPE_BOOL ||
        !state.operandStack.items[0].data.boolVal ||
        !state.operandStack.items[1].data.boolVal) {
        return false;
    }

    /* dup reports an error when no operand is available. */
    state.operandStack.top = -1;
    state.lastError = OK;
    if (execStack(&state, "dup") != ERROR ||
        state.lastError != ERR_STACK_UNDERFLOW ||
        state.operandStack.top != -1) {
        return false;
    }

    /* dup cannot write beyond the fixed operand-stack capacity. */
    state.operandStack.top = -1;
    state.lastError = OK;
    for (i = 0; i < MAX_OPERAND_STACK; ++i) {
        if (pushOperand(&state, makeNumber((double)i)) != OK) {
            return false;
        }
    }
    if (execStack(&state, "dup") != ERROR ||
        state.lastError != ERR_INVALID_STATE ||
        state.operandStack.top != MAX_OPERAND_STACK - 1 ||
        state.operandStack.items[MAX_OPERAND_STACK - 1].data.numVal !=
            (double)(MAX_OPERAND_STACK - 1)) {
        return false;
    }

    /* exch swaps the complete top two objects. */
    state.operandStack.top = -1;
    state.lastError = OK;
    if (pushOperand(&state, makeNumber(42.0)) != OK ||
        pushOperand(&state, makeBoolean(false)) != OK ||
        execStack(&state, "exch") != OK ||
        state.operandStack.top != 1 ||
        state.operandStack.items[0].type != TYPE_BOOL ||
        state.operandStack.items[0].data.boolVal ||
        state.operandStack.items[1].type != TYPE_NUM ||
        state.operandStack.items[1].data.numVal != 42.0) {
        return false;
    }

    /* exch needs two operands and must preserve a lone operand on failure. */
    state.operandStack.top = -1;
    state.lastError = OK;
    if (pushOperand(&state, makeNumber(7.0)) != OK ||
        execStack(&state, "exch") != ERROR ||
        state.lastError != ERR_STACK_UNDERFLOW ||
        state.operandStack.top != 0 ||
        state.operandStack.items[0].type != TYPE_NUM ||
        state.operandStack.items[0].data.numVal != 7.0) {
        return false;
    }

    /* pstack accepts an empty stack and does not modify it. */
    state.operandStack.top = -1;
    state.lastError = ERR_STACK_UNDERFLOW;
    if (execStack(&state, "pstack") != OK ||
        state.lastError != OK ||
        state.operandStack.top != -1) {
        return false;
    }

    /* Unsupported stack-operator names are rejected. */
    state.operandStack.top = -1;
    state.lastError = OK;
    if (execStack(&state, "unknown") != ERROR ||
        state.lastError != ERR_UNKNOWN_OPERATOR ||
        state.operandStack.top != -1) {
        return false;
    }

    return true;
}

/* Demonstration prompt for the implemented operators.
 * Stack and current point persist across input lines. On an error, skip the
 * remaining line; earlier successful tokens remain applied.
 */
static int runPostScriptInteractive(bool graphicsOnly)
{
    static InterpreterState state;
    char line[MAX_INPUT_LINE_LENGTH];

    state.operandStack.top = -1;
    printf("Enter %s in PostScript order. Type 'quit' to exit.\n",
           graphicsOnly ? "numbers and graphics operators" :
           "numbers, Booleans, and operators (use pstack to see results)");
    for (;;) {
        char *token;
        size_t length;
        printf("%s> ", graphicsOnly ? "graphics" : "postscript");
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
                    fprintf(stderr, "%s error: operand stack is full.\n",
                            graphicsOnly ? "Graphics" : "Stack");
                    break;
                }
            } else {
                int status;
                if (!graphicsOnly && isArithmeticOperator(token)) {
                    status = execArithmetic(&state, token);
                } else if (!graphicsOnly &&
                           (strcmp(token, "eq") == 0 || strcmp(token, "gt") == 0 ||
                            strcmp(token, "lt") == 0)) {
                    status = execComparison(&state, token);
                } else if (!graphicsOnly &&
                           (strcmp(token, "pop") == 0 || strcmp(token, "dup") == 0 ||
                            strcmp(token, "exch") == 0 || strcmp(token, "pstack") == 0)) {
                    status = execStack(&state, token);
                } else {
                    status = execGraphics(&state, token);
                }
                if (status != OK) {
                    break;
                }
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
    printf("Enter '<value> <eq|gt|lt|add|sub|mul|div> <value>'. "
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
                    "<eq|gt|lt|add|sub|mul|div> <number|Boolean>'.\n");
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

        int result = isArithmeticOperator(op) ? execArithmetic(&state, op)
                                              : execComparison(&state, op);
        if (result == OK) {
            printTop(&state);
        }
    }

    return 0;
}

int main(int argc, char *argv[])
{
    if (argc == 2 && strcmp(argv[1], "--graphics") == 0) {
        return runPostScriptInteractive(true);
    }
    if (argc == 2 && strcmp(argv[1], "--interactive") == 0) {
        return runPostScriptInteractive(false);
    }
    if (argc == 2 && strcmp(argv[1], "--test") == 0) {
        bool comparisonTestsPassed = runComparisonTests();
        bool stackTestsPassed = runStackTests();

        if (!comparisonTestsPassed) {
            fprintf(stderr, "Comparison self-tests failed.\n");
        }
        if (!stackTestsPassed) {
            fprintf(stderr, "Stack self-tests failed.\n");
        }
        if (!comparisonTestsPassed || !stackTestsPassed) {
            return 1;
        }
        printf("Comparison and stack self-tests passed.\n");
        return 0;
    }
    if (argc != 1) {
        fprintf(stderr, "Usage: %s [--test|--graphics|--interactive]\n", argv[0]);
        return 1;
    }

    return runInteractive();
}
