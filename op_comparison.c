/*---------------------------------------------------------------------------------------
  File: op_comparison.c
  Main Functions: Implementation of Comparison Operators (SRS 5.3: eq, gt, lt)
                  Exported for Direct O(1) systemDict Function-Pointer Dispatch
  Course: Advanced Data Structures (Prof. Lee Jong Yun)
  Owner: Zulfiqar Ali
  Date: December 6, 2026
  Included functions: compareNumbers()  [static]
                      opEq()            [public]
                      opGt()            [public]
                      opLt()            [public]
  @Copyright by Chungbuk National University School of Computer Science
---------------------------------------------------------------------------------------*/

#include "interpreter.h"
#include <string.h>

/*---------------------------------------------------------------------------------------
  Interface: static int compareNumbers(InterpreterState *state, bool isGt)
  Function:  Shared numeric relational comparison helper for opGt() and opLt().
  Parameters:
    - [in,out] state : Active interpreter state.
    - [in]     isGt  : true for greater-than ('gt'), false for less-than ('lt').
  Return:    OK (0) on success; ERROR (-1) with ERR_STACK_UNDERFLOW or
             ERR_TYPE_MISMATCH on failure.
  Pre/Post:  Validation precedes stack mutation so errors preserve operandStack.
---------------------------------------------------------------------------------------*/
static int compareNumbers(InterpreterState *state, bool isGt) {
    double num1;
    double num2;

    if (getTwoNumbers(state, &num1, &num2) != OK) {
        return ERROR;
    }
    /* 피연산자 2개를 꺼내고 결과 1개를 넣는 것 = top을 1 내리고 그 칸에 결과 저장 */
    state->operandStack.items[--state->operandStack.top] =
        makeBoolean(isGt ? (num1 > num2) : (num1 < num2));
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int opEq(InterpreterState *state)
  Function:  Execute PostScript 'eq' (any1 any2 -> bool) following the Adobe Red Book:
             operands of different types are not equal (false, not typecheck).
             The operand stack only ever holds numbers, Booleans, and literal names.
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    OK (0) on success; ERROR (-1) with ERR_STACK_UNDERFLOW when fewer than
             2 operands exist.
  Pre/Post:  On ERROR, operandStack remains untouched.
---------------------------------------------------------------------------------------*/
int opEq(InterpreterState *state) {
    const Object *a;
    const Object *b;
    bool          result;

    if (requireOperands(state, 2) != OK) {
        return ERROR;
    }
    a = peekOperand(state, 1);
    b = peekOperand(state, 0);

    if (a->type != b->type) {
        result = false;                                   /* 타입이 다르면 false */
    } else if (a->type == TYPE_NUM) {
        result = (a->data.numVal == b->data.numVal);
    } else if (a->type == TYPE_BOOL) {
        result = (a->data.boolVal == b->data.boolVal);
    } else {
        result = (strcmp(a->data.strVal, b->data.strVal) == 0);   /* TYPE_LITERAL */
    }

    state->operandStack.items[--state->operandStack.top] = makeBoolean(result);
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int opGt(InterpreterState *state)
  Function:  Execute PostScript 'gt' (num1 num2 -> num1 > num2).
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    OK (0) on success; ERROR (-1) on validation failure.
---------------------------------------------------------------------------------------*/
int opGt(InterpreterState *state) {
    return compareNumbers(state, true);
}

/*---------------------------------------------------------------------------------------
  Interface: int opLt(InterpreterState *state)
  Function:  Execute PostScript 'lt' (num1 num2 -> num1 < num2).
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    OK (0) on success; ERROR (-1) on validation failure.
---------------------------------------------------------------------------------------*/
int opLt(InterpreterState *state) {
    return compareNumbers(state, false);
}
