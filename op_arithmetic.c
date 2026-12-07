/*---------------------------------------------------------------------------------------
  File: op_arithmetic.c
  Main Functions: Implementation of Arithmetic Operators (SRS 5.2: add, sub, mul, div)
                  Exported for Direct O(1) systemDict Function-Pointer Dispatch
  Course: Advanced Data Structures (Prof. Lee Jong Yun)
  Owner: Hyoseok Oh
  Date: December 6, 2026
  Included functions: commitBinaryResult()  [static]
                      opAdd()               [public]
                      opSub()               [public]
                      opMul()               [public]
                      opDiv()               [public]
  @Copyright by Chungbuk National University School of Computer Science
---------------------------------------------------------------------------------------*/

#include "interpreter.h"
#include <math.h>

/*---------------------------------------------------------------------------------------
  Interface: static int commitBinaryResult(InterpreterState *state, double result)
  Function:  Replace the two operands with the result: verify the result is finite,
             then lower top by one and store the result in that slot.
  Parameters:
    - [in,out] state  : Active interpreter state with 2 checked numbers on the stack.
    - [in]     result : Computed arithmetic result.
  Return:    OK (0) on success; ERROR (-1) with ERR_UNDEFINED_RESULT (undefinedresult)
             if the result is Inf or NaN.
  Pre/Post:  On ERROR, both operands remain on the stack.
---------------------------------------------------------------------------------------*/
static int commitBinaryResult(InterpreterState *state, double result) {
    if (!isfinite(result)) {
        state->lastError = ERR_UNDEFINED_RESULT;
        return ERROR;
    }
    /* 피연산자 2개를 꺼내고 결과 1개를 넣는 것 = top을 1 내리고 그 칸에 결과 저장 */
    state->operandStack.items[--state->operandStack.top] = makeNumber(result);
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int opAdd(InterpreterState *state)
  Function:  Execute PostScript 'add' (num1 num2 -> num1 + num2).
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    OK (0) on success; ERROR (-1) with lastError set on failure.
  Pre/Post:  On ERROR, operandStack remains unmodified.
---------------------------------------------------------------------------------------*/
int opAdd(InterpreterState *state) {
    double num1;
    double num2;

    if (getTwoNumbers(state, &num1, &num2) != OK) {
        return ERROR;
    }
    return commitBinaryResult(state, num1 + num2);
}

/*---------------------------------------------------------------------------------------
  Interface: int opSub(InterpreterState *state)
  Function:  Execute PostScript 'sub' (num1 num2 -> num1 - num2), preserving order.
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    OK (0) on success; ERROR (-1) with lastError set on failure.
  Pre/Post:  Computes (TOS-1) - (TOS) so "10 3 sub" yields 7.
---------------------------------------------------------------------------------------*/
int opSub(InterpreterState *state) {
    double num1;
    double num2;

    if (getTwoNumbers(state, &num1, &num2) != OK) {
        return ERROR;
    }
    return commitBinaryResult(state, num1 - num2);
}

/*---------------------------------------------------------------------------------------
  Interface: int opMul(InterpreterState *state)
  Function:  Execute PostScript 'mul' (num1 num2 -> num1 * num2).
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    OK (0) on success; ERROR (-1) with lastError set on failure.
  Pre/Post:  On ERROR, operandStack remains unmodified.
---------------------------------------------------------------------------------------*/
int opMul(InterpreterState *state) {
    double num1;
    double num2;

    if (getTwoNumbers(state, &num1, &num2) != OK) {
        return ERROR;
    }
    return commitBinaryResult(state, num1 * num2);
}

/*---------------------------------------------------------------------------------------
  Interface: int opDiv(InterpreterState *state)
  Function:  Execute PostScript 'div' (num1 num2 -> num1 / num2) with zero-divisor guard.
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    OK (0) on success; ERROR (-1) with ERR_DIV_ZERO, ERR_STACK_UNDERFLOW,
             ERR_TYPE_MISMATCH, or ERR_UNDEFINED_RESULT on failure.
  Pre/Post:  When divisor == 0.0, [num1, 0] remain intact on operandStack.
---------------------------------------------------------------------------------------*/
int opDiv(InterpreterState *state) {
    double num1;
    double num2;

    if (getTwoNumbers(state, &num1, &num2) != OK) {
        return ERROR;
    }
    /* 0.0 (또는 -0.0) 나눗셈은 스택을 변경하기 전에 차단 */
    if (num2 == 0.0) {
        state->lastError = ERR_DIV_ZERO;
        return ERROR;
    }
    return commitBinaryResult(state, num1 / num2);
}
