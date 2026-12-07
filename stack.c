/*---------------------------------------------------------------------------------------
  File: stack.c
  Main Functions: Object Constructors, LIFO OperandStack Operations (requireOperands,
                  getTwoNumbers, push, pop, peek), and PostScript Object Formatting
  Course: Advanced Data Structures (Prof. Lee Jong Yun)
  Authors: Hyoseok Oh, Ghulam Muhammad
  Date: December 6, 2026
  Included functions: makeStringObj()    [static]
                      makeNumber()
                      makeBoolean()
                      makeLiteral()
                      makeName()
                      makeOperator()
                      requireOperands()
                      getTwoNumbers()
                      pushOperand()
                      popOperand()
                      peekOperand()
                      formatObject()
  @Copyright by Chungbuk National University School of Computer Science
---------------------------------------------------------------------------------------*/

#include "interpreter.h"
#include <string.h>

/*---------------------------------------------------------------------------------------
  Interface: static Object makeStringObj(ObjType type, const char *name)
  Function:  Construct a TYPE_LITERAL or TYPE_NAME Object holding a copy of name.
  Parameters:
    - [in] type : Object type tag (TYPE_LITERAL or TYPE_NAME).
    - [in] name : NUL-terminated symbol string shorter than MAX_TOKEN_LENGTH.
  Return:    Constructed Object.
  Pre/Post:  Pre: strlen(name) < MAX_TOKEN_LENGTH (the parser guarantees this).
---------------------------------------------------------------------------------------*/
static Object makeStringObj(ObjType type, const char *name) {
    Object obj;

    obj.type = type;
    strcpy(obj.data.strVal, name);
    return obj;
}

/*---------------------------------------------------------------------------------------
  Interface: Object makeNumber(double value)
  Function:  Construct a TYPE_NUM Object holding an IEEE 754 double value.
  Parameters:
    - [in] value : Numeric payload.
  Return:    Object with type == TYPE_NUM and data.numVal == value.
---------------------------------------------------------------------------------------*/
Object makeNumber(double value) {
    Object obj;

    obj.type        = TYPE_NUM;
    obj.data.numVal = value;
    return obj;
}

/*---------------------------------------------------------------------------------------
  Interface: Object makeBoolean(bool value)
  Function:  Construct a TYPE_BOOL Object holding a C99 bool value.
  Parameters:
    - [in] value : Boolean payload (true or false).
  Return:    Object with type == TYPE_BOOL and data.boolVal == value.
---------------------------------------------------------------------------------------*/
Object makeBoolean(bool value) {
    Object obj;

    obj.type         = TYPE_BOOL;
    obj.data.boolVal = value;
    return obj;
}

/*---------------------------------------------------------------------------------------
  Interface: Object makeLiteral(const char *name)
  Function:  Construct a TYPE_LITERAL Object storing a symbol name without leading '/'.
  Parameters:
    - [in] name : NUL-terminated literal name (< MAX_TOKEN_LENGTH bytes).
  Return:    Object with type == TYPE_LITERAL.
---------------------------------------------------------------------------------------*/
Object makeLiteral(const char *name) {
    return makeStringObj(TYPE_LITERAL, name);
}

/*---------------------------------------------------------------------------------------
  Interface: Object makeName(const char *name)
  Function:  Construct a TYPE_NAME Object storing an executable symbol/operator name.
  Parameters:
    - [in] name : NUL-terminated identifier (< MAX_TOKEN_LENGTH bytes).
  Return:    Object with type == TYPE_NAME.
---------------------------------------------------------------------------------------*/
Object makeName(const char *name) {
    return makeStringObj(TYPE_NAME, name);
}

/*---------------------------------------------------------------------------------------
  Interface: Object makeOperator(OperatorFn fn)
  Function:  Construct a TYPE_OPERATOR Object wrapping a built-in C handler pointer.
  Parameters:
    - [in] fn : Built-in operator function pointer stored in systemDict.
  Return:    Object with type == TYPE_OPERATOR and data.opFn == fn.
---------------------------------------------------------------------------------------*/
Object makeOperator(OperatorFn fn) {
    Object obj;

    obj.type      = TYPE_OPERATOR;
    obj.data.opFn = fn;
    return obj;
}

/*---------------------------------------------------------------------------------------
  Interface: int requireOperands(InterpreterState *state, int needed)
  Function:  Check that at least 'needed' operands are on operandStack.
  Parameters:
    - [in,out] state  : Active interpreter state (records lastError on failure).
    - [in]     needed : Minimum required operand count (1 or 2).
  Return:    OK (0) if enough operands exist; ERROR (-1) with ERR_STACK_UNDERFLOW.
  Pre/Post:  Never alters operandStack (Validate-Before-Mutate guard).
---------------------------------------------------------------------------------------*/
int requireOperands(InterpreterState *state, int needed) {
    /* 원소 개수 = top + 1 이므로 top + 1 < needed 이면 부족 */
    if (state->operandStack.top < needed - 1) {
        state->lastError = ERR_STACK_UNDERFLOW;
        return ERROR;
    }
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int getTwoNumbers(InterpreterState *state, double *below, double *top)
  Function:  Shared operand check for add/sub/mul/div, gt/lt, and moveto/lineto:
             verify that the top two operands are numbers and read them without
             removing them.
  Parameters:
    - [in,out] state : Active interpreter state (records lastError on failure).
    - [out]    below : Receives the second operand from the top (num1, or x).
    - [out]    top   : Receives the top operand (num2, or y).
  Return:    OK (0) on success; ERROR (-1) with ERR_STACK_UNDERFLOW or ERR_TYPE_MISMATCH.
  Pre/Post:  Never alters operandStack; the caller removes the operands after its
             own checks pass.
---------------------------------------------------------------------------------------*/
int getTwoNumbers(InterpreterState *state, double *below, double *top) {
    const Object *a;
    const Object *b;

    if (requireOperands(state, 2) != OK) {
        return ERROR;
    }
    a = peekOperand(state, 1);
    b = peekOperand(state, 0);
    if (a->type != TYPE_NUM || b->type != TYPE_NUM) {
        state->lastError = ERR_TYPE_MISMATCH;
        return ERROR;
    }
    *below = a->data.numVal;
    *top   = b->data.numVal;
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int pushOperand(InterpreterState *state, Object value)
  Function:  Push an Object onto the top of state->operandStack.
  Parameters:
    - [in,out] state : Active interpreter state.
    - [in]     value : Object to copy onto operandStack.
  Return:    OK (0) on success; ERROR (-1) with ERR_STACK_OVERFLOW when full.
  Pre/Post:  On ERROR, operandStack remains unmodified.
---------------------------------------------------------------------------------------*/
int pushOperand(InterpreterState *state, Object value) {
    if (state->operandStack.top >= MAX_OPERAND_STACK - 1) {
        state->lastError = ERR_STACK_OVERFLOW;
        return ERROR;
    }
    state->operandStack.items[++state->operandStack.top] = value;
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int popOperand(InterpreterState *state)
  Function:  Remove the top Object from state->operandStack.
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    OK (0) on success; ERROR (-1) with ERR_STACK_UNDERFLOW when empty.
  Pre/Post:  On ERROR, operandStack.top remains unchanged.
---------------------------------------------------------------------------------------*/
int popOperand(InterpreterState *state) {
    if (requireOperands(state, 1) != OK) {
        return ERROR;
    }
    state->operandStack.top--;
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: const Object *peekOperand(const InterpreterState *state, int offset)
  Function:  Return a read-only pointer to the operand 'offset' places below the top
             without copying the 264-byte Object.
  Parameters:
    - [in] state  : Read-only pointer to InterpreterState.
    - [in] offset : Distance below TOS (0 == TOS, 1 == TOS-1).
  Return:    Pointer to stack slot (top - offset).
  Pre/Post:  Pre: requireOperands(state, offset + 1) == OK.
---------------------------------------------------------------------------------------*/
const Object *peekOperand(const InterpreterState *state, int offset) {
    return &state->operandStack.items[state->operandStack.top - offset];
}

/*---------------------------------------------------------------------------------------
  Interface: void formatObject(const Object *value, char *buf, size_t size)
  Function:  Write the PostScript text form of an Object (the form pstack and the
             OffendingCommand field use) into buf. Numbers use "%.15g", so integral
             values print without exponent (1234567) and 0.1 0.2 add prints 0.3.
  Parameters:
    - [in]  value : Read-only pointer to the Object to format.
    - [out] buf   : Destination character buffer.
    - [in]  size  : Capacity of buf in bytes (including the terminating NUL).
  Return:    None (void).
  Pre/Post:  buf is always NUL-terminated; output is truncated to fit.
---------------------------------------------------------------------------------------*/
void formatObject(const Object *value, char *buf, size_t size) {
    switch (value->type) {
    case TYPE_NUM:
        /* IEEE 754에서 -0 + 0 = +0 이므로 0 -5 mul 결과(-0)도 0으로 출력된다 */
        snprintf(buf, size, "%.15g", value->data.numVal + 0.0);
        break;
    case TYPE_BOOL:
        snprintf(buf, size, "%s", value->data.boolVal ? "true" : "false");
        break;
    case TYPE_LITERAL:
        snprintf(buf, size, "/%s", value->data.strVal);
        break;
    case TYPE_NAME:
        snprintf(buf, size, "%s", value->data.strVal);
        break;
    default:
        /* 연산자 객체에는 이름 문자열이 없으므로 PostScript 관례 표기를 쓴다 */
        snprintf(buf, size, "--nostringval--");
        break;
    }
}
