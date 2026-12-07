/*---------------------------------------------------------------------------------------
  File: op_graphics.c
  Main Functions: Implementation of Graphics Path Operators (SRS 5.7: newpath, moveto,
                  lineto, stroke, showpage) Exported for Direct O(1) systemDict
                  Dispatch & Single-Page Retained Stroke Recording
  Course: Advanced Data Structures (Prof. Lee Jong Yun)
  Owner: Akhtamov Azimjon
  Date: December 7, 2026
  Included functions: appendPathVertex()  [static]
                      opNewPath()         [public]
                      opMoveTo()          [public]
                      opLineTo()          [public]
                      opStroke()          [public]
                      opShowPage()        [public]
  @Copyright by Chungbuk National University School of Computer Science
---------------------------------------------------------------------------------------*/

#include "interpreter.h"

/*---------------------------------------------------------------------------------------
  Interface: static int appendPathVertex(InterpreterState *state, bool isMove,
                                         const char *opName)
  Function:  Shared implementation for opMoveTo() and opLineTo(): check the 2 numeric
             coordinates, the current point (lineto), and vertex capacity, then append
             the vertex to the current path. A moveto right after a moveto replaces
             that point instead of appending (PostScript path semantics).
  Parameters:
    - [in,out] state  : Active interpreter state holding operandStack and graphics.
    - [in]     isMove : true for moveto (always starts subpath), false for lineto.
    - [in]     opName : Operator label ("moveto" or "lineto") for [Graphics] log.
  Return:    OK (0) on success; ERROR (-1) with ERR_STACK_UNDERFLOW, ERR_TYPE_MISMATCH,
             ERR_NO_CURRENT_POINT (lineto without a preceding moveto), or ERR_INPUT_LIMIT.
  Pre/Post:  On ERROR, operandStack and graphics remain untouched. Numbers on the stack
             are always finite (parser and arithmetic guarantee it).
---------------------------------------------------------------------------------------*/
static int appendPathVertex(InterpreterState *state, bool isMove, const char *opName) {
    GraphicsState *g       = &state->graphics;
    bool           hasPath = (g->pointCount > g->paintedCount);   /* 현재점 존재 여부 */
    GraphicsPoint *pt;
    double         x;
    double         y;

    if (getTwoNumbers(state, &x, &y) != OK) {
        return ERROR;
    }
    if (!isMove && !hasPath) {
        /* PostScript 표준: 현재점이 없으면 lineto는 nocurrentpoint 오류 */
        state->lastError = ERR_NO_CURRENT_POINT;
        return ERROR;
    }

    /* 모든 검증 통과 후에만 정점 기록 및 피연산자 2개 제거 */
    if (isMove && hasPath && g->points[g->pointCount - 1].startsSubpath) {
        pt = &g->points[g->pointCount - 1];     /* 연속 moveto: 앞 moveto 점을 대체 */
    } else if (g->pointCount < MAX_PAGE_POINTS) {
        pt = &g->points[g->pointCount++];
    } else {
        state->lastError = ERR_INPUT_LIMIT;
        return ERROR;
    }
    pt->x             = x;
    pt->y             = y;
    pt->startsSubpath = isMove;
    state->operandStack.top -= 2;

    printf("[Graphics] %s (%.2f, %.2f)\n", opName, x + 0.0, y + 0.0);
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int opNewPath(InterpreterState *state)
  Function:  Execute PostScript 'newpath': discard the pending (unpainted) path while
             keeping previously stroked paths.
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    Always OK (0).
---------------------------------------------------------------------------------------*/
int opNewPath(InterpreterState *state) {
    GraphicsState *g = &state->graphics;

    g->pointCount = g->paintedCount;
    printf("[Graphics] newpath\n");
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int opMoveTo(InterpreterState *state)
  Function:  Execute PostScript 'moveto' (x y -> --).
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    OK (0) on success; ERROR (-1) with lastError set on failure.
---------------------------------------------------------------------------------------*/
int opMoveTo(InterpreterState *state) {
    return appendPathVertex(state, true, "moveto");
}

/*---------------------------------------------------------------------------------------
  Interface: int opLineTo(InterpreterState *state)
  Function:  Execute PostScript 'lineto' (x y -> --).
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    OK (0) on success; ERROR (-1) with lastError set on failure.
---------------------------------------------------------------------------------------*/
int opLineTo(InterpreterState *state) {
    return appendPathVertex(state, false, "lineto");
}

/*---------------------------------------------------------------------------------------
  Interface: int opStroke(InterpreterState *state)
  Function:  Execute PostScript 'stroke': commit all pending vertices up to pointCount
             to paintedCount and clear the current point.
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    Always OK (0).
  Pre/Post:  An empty pending path is a valid no-op, as in PostScript.
---------------------------------------------------------------------------------------*/
int opStroke(InterpreterState *state) {
    state->graphics.paintedCount = state->graphics.pointCount;
    printf("[Graphics] stroke\n");
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int opShowPage(InterpreterState *state)
  Function:  Execute PostScript 'showpage': mark the page ready for the viewer and
             clear any unstroked pending path (initgraphics), so subsequent lineto
             cannot reuse an old current point.
  Parameters:
    - [in,out] state : Active interpreter state.
  Return:    Always OK (0).
  Pre/Post:  Operand stack is untouched. Post: graphics.pageShown == true and
             pointCount == paintedCount.
---------------------------------------------------------------------------------------*/
int opShowPage(InterpreterState *state) {
    GraphicsState *g = &state->graphics;

    g->pointCount = g->paintedCount;
    g->pageShown  = true;
    printf("[Graphics] showpage\n");
    return OK;
}
