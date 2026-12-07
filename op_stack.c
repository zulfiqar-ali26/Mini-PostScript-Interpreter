/*---------------------------------------------------------------------------------------
  File: op_stack.c
  Main Functions: Implementation of Stack & Output Operators (SRS 5.4: pop, dup, exch,
                  pstack) Exported for Direct O(1) systemDict Function-Pointer Dispatch
  Course: Advanced Data Structures (Prof. Lee Jong Yun)
  Owner: Ghulam Muhammad
  Date: December 6, 2026
  Included functions: opPop()     [public]
                      opDup()     [public]
                      opExch()    [public]
                      opPstack()  [public]
  @Copyright by Chungbuk National University School of Computer Science
---------------------------------------------------------------------------------------*/

#include "interpreter.h"

/*---------------------------------------------------------------------------------------
  Interface: int opPop(InterpreterState *state)
  Function:  Execute PostScript 'pop': remove the top element from operandStack.
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    OK (0) on success; ERROR (-1) with ERR_STACK_UNDERFLOW.
---------------------------------------------------------------------------------------*/
int opPop(InterpreterState *state) {
    return popOperand(state);
}

/*---------------------------------------------------------------------------------------
  Interface: int opDup(InterpreterState *state)
  Function:  Execute PostScript 'dup': duplicate the top element onto operandStack.
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    OK (0) on success; ERROR (-1) with ERR_STACK_UNDERFLOW or
             ERR_STACK_OVERFLOW.
---------------------------------------------------------------------------------------*/
int opDup(InterpreterState *state) {
    if (requireOperands(state, 1) != OK) {
        return ERROR;
    }
    return pushOperand(state, *peekOperand(state, 0));
}

/*---------------------------------------------------------------------------------------
  Interface: int opExch(InterpreterState *state)
  Function:  Execute PostScript 'exch': swap the top two elements on operandStack.
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    OK (0) on success; ERROR (-1) with ERR_STACK_UNDERFLOW.
  Pre/Post:  On ERROR, operandStack remains unmodified.
---------------------------------------------------------------------------------------*/
int opExch(InterpreterState *state) {
    Object *items = state->operandStack.items;
    int     top   = state->operandStack.top;
    Object  tmp;

    if (requireOperands(state, 2) != OK) {
        return ERROR;
    }
    tmp            = items[top];
    items[top]     = items[top - 1];
    items[top - 1] = tmp;
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int opPstack(InterpreterState *state)
  Function:  Execute PostScript 'pstack': print every operand from the top down,
             one per line, without changing the stack.
  Parameters:
    - [in] state : Active interpreter state.
  Return:    Always OK (0); an empty stack prints nothing.
---------------------------------------------------------------------------------------*/
int opPstack(InterpreterState *state) {
    char text[MAX_TOKEN_LENGTH + 1];   /* '/' + 255자 이름 + NUL */
    int  i;

    for (i = state->operandStack.top; i >= 0; --i) {
        formatObject(&state->operandStack.items[i], text, sizeof(text));
        printf("%s\n", text);
    }
    return OK;
}
