/* The prototype has no shared header yet. Include it with its CLI renamed
 * so these tests call the actual handler and shared operand helpers.
 */
#define main interpreter_main
#include "../main.c"
#undef main
#include <assert.h>

static InterpreterState state;
static InterpreterState before;

static void reset(void)
{
    memset(&state, 0, sizeof(state));
    state.operandStack.top = -1;
}

static void expectFailure(const char *op, int error)
{
    before = state;
    assert(execGraphics(&state, op) == ERROR);
    assert(state.lastError == error);
    assert(memcmp(&state.operandStack, &before.operandStack,
                  sizeof(state.operandStack)) == 0);
    assert(state.graphics.hasPoint == before.graphics.hasPoint);
    assert(state.graphics.x == before.graphics.x);
    assert(state.graphics.y == before.graphics.y);
    assert(memcmp(&state.graphics, &before.graphics,
                  sizeof(state.graphics)) == 0);
}

int main(void)
{
    const char *coordinates[] = {"moveto", "lineto"};
    const char *noOperands[] = {"newpath", "stroke", "showpage"};
    size_t i;
    int type;
    int position;

    reset();
    assert(execGraphics(&state, "newpath") == OK);
    assert(pushOperand(&state, makeBoolean(true)) == OK);
    assert(pushOperand(&state, makeNumber(-12.5)) == OK);
    assert(pushOperand(&state, makeNumber(80.25)) == OK);
    assert(execGraphics(&state, "moveto") == OK);
    assert(state.operandStack.top == 0);
    assert(state.operandStack.items[0].data.boolVal);
    assert(state.graphics.hasPoint);
    assert(state.graphics.x == -12.5 && state.graphics.y == 80.25);
    assert(pushOperand(&state, makeNumber(100)) == OK);
    assert(pushOperand(&state, makeNumber(200)) == OK);
    assert(execGraphics(&state, "lineto") == OK);
    assert(state.graphics.x == 100 && state.graphics.y == 200);
    assert(execGraphics(&state, "showpage") == OK);
    assert(state.graphics.hasPoint && state.graphics.x == 100);
    assert(execGraphics(&state, "stroke") == OK);
    assert(!state.graphics.hasPoint && state.operandStack.top == 0);
    assert(execGraphics(&state, "stroke") == OK); /* Empty path is valid. */
    assert(pushOperand(&state, makeNumber(3)) == OK);
    assert(pushOperand(&state, makeNumber(4)) == OK);
    assert(execGraphics(&state, "lineto") == OK); /* No point: start subpath. */
    assert(state.graphics.hasPoint && state.graphics.y == 4);
    assert(execGraphics(&state, "newpath") == OK);
    assert(!state.graphics.hasPoint);

    for (i = 0; i < sizeof(coordinates) / sizeof(coordinates[0]); ++i) {
        reset();
        state.graphics.hasPoint = true;
        state.graphics.x = 7;
        state.graphics.y = 9;
        expectFailure(coordinates[i], ERR_STACK_UNDERFLOW);
        assert(pushOperand(&state, makeNumber(5)) == OK);
        expectFailure(coordinates[i], ERR_STACK_UNDERFLOW);
        for (type = TYPE_BOOL; type <= TYPE_PROC; ++type) {
            for (position = 0; position < 2; ++position) {
                state.operandStack.top = 1;
                state.operandStack.items[0] = makeNumber(5);
                state.operandStack.items[1] = makeNumber(6);
                state.operandStack.items[position].type = (ObjType)type;
                expectFailure(coordinates[i], ERR_TYPE_MISMATCH);
            }
        }
        reset();
        while (state.operandStack.top < MAX_OPERAND_STACK - 1) {
            assert(pushOperand(&state, makeNumber(2)) == OK);
        }
        assert(execGraphics(&state, coordinates[i]) == OK);
        assert(state.operandStack.top == MAX_OPERAND_STACK - 3);
    }

    for (i = 0; i < sizeof(noOperands) / sizeof(noOperands[0]); ++i) {
        reset();
        assert(execGraphics(&state, noOperands[i]) == OK);
        assert(state.operandStack.top == -1);
        while (state.operandStack.top < MAX_OPERAND_STACK - 1) {
            assert(pushOperand(&state, makeBoolean(false)) == OK);
        }
        before = state;
        assert(execGraphics(&state, noOperands[i]) == OK);
        assert(memcmp(&state.operandStack, &before.operandStack,
                      sizeof(state.operandStack)) == 0);
    }

    reset();
    /* Preserve committed strokes, discard only an unfinished new path. */
    pushOperand(&state, makeNumber(10));
    pushOperand(&state, makeNumber(20));
    assert(execGraphics(&state, "moveto") == OK);
    pushOperand(&state, makeNumber(30));
    pushOperand(&state, makeNumber(40));
    assert(execGraphics(&state, "lineto") == OK);
    assert(state.graphics.paintedCount == 0);
    assert(state.graphics.pointCount == 2);
    assert(state.graphics.points[0].startsSubpath);
    assert(!state.graphics.points[1].startsSubpath);
    assert(execGraphics(&state, "stroke") == OK);
    assert(state.graphics.paintedCount == 2);
    pushOperand(&state, makeNumber(50));
    pushOperand(&state, makeNumber(60));
    assert(execGraphics(&state, "lineto") == OK);
    assert(state.graphics.points[2].startsSubpath);
    assert(execGraphics(&state, "newpath") == OK);
    assert(state.graphics.pointCount == 2);
    assert(state.graphics.paintedCount == 2);
    before = state;
    assert(execGraphics(&state, "showpage") == OK);
    assert(memcmp(&state.graphics, &before.graphics, sizeof(state.graphics)) == 0);

    /* Capacity and invalid coordinates must not consume operands or geometry. */
    state.graphics.pointCount = MAX_PAGE_POINTS;
    pushOperand(&state, makeNumber(1));
    pushOperand(&state, makeNumber(2));
    expectFailure("moveto", ERR_INPUT_LIMIT);
    expectFailure("lineto", ERR_INPUT_LIMIT);
    assert(execGraphics(&state, "newpath") == OK);
    assert(execGraphics(&state, "moveto") == OK);
    pushOperand(&state, makeNumber(INFINITY));
    pushOperand(&state, makeNumber(2));
    expectFailure("moveto", ERR_INVALID_COORDINATE);
    state.operandStack.items[0] = makeNumber(NAN);
    expectFailure("lineto", ERR_INVALID_COORDINATE);

    reset();
    expectFailure("fill", ERR_UNKNOWN_OPERATOR);
    expectFailure(NULL, ERR_INVALID_STATE);
    state.operandStack.top = -2;
    expectFailure("moveto", ERR_INVALID_STATE);
    state.operandStack.top = MAX_OPERAND_STACK;
    expectFailure("showpage", ERR_INVALID_STATE);
    assert(execGraphics(NULL, "newpath") == ERROR);
    reset();
    state.lastError = ERR_TYPE_MISMATCH;
    assert(execGraphics(&state, "showpage") == OK);
    assert(state.lastError == OK);
    puts("Graphics tests passed.");
    return 0;
}
