/*---------------------------------------------------------------------------------------
  File: tests/selftest.c
  Main Functions: Unified Self-Test Suite (--test) Verifying Struct Sizes, Stack
                  Boundaries, Chaining HashTable (19 systemDict Entries & Collisions),
                  All 4 Operator Modules (16 Operators) + quit, Streaming Parser,
                  Standard Error Reporting, and Stop-on-Error Semantics
  Course: Advanced Data Structures (Prof. Lee Jong Yun)
  Authors: Team Integration (Hyoseok Oh, Zulfiqar Ali, Ghulam Muhammad, Akhtamov Azimjon)
  Date: December 7, 2026
  Included functions: checkDoubleNear()          [static]
                      testLayoutAndStack()       [static]
                      testSystemDictAndHash()    [static]
                      testArithmeticModule()     [static]
                      testComparisonModule()     [static]
                      testStackModule()          [static]
                      testGraphicsModule()       [static]
                      testParserAndIntegration() [static]
                      testStandardReporting()    [static]
                      testStreamStopOnError()    [static]
                      runSelfTests()             [public]
  @Copyright by Chungbuk National University School of Computer Science
---------------------------------------------------------------------------------------*/

#include "../interpreter.h"
#include <math.h>
#include <string.h>

/*---------------------------------------------------------------------------------------
  Interface: static bool checkDoubleNear(double actual, double expected, double eps)
  Function:  Compare two finite IEEE 754 doubles within tolerance eps.
  Parameters:
    - [in] actual   : Computed floating-point value.
    - [in] expected : Reference value.
    - [in] eps      : Allowed absolute difference.
  Return:    true if both values are finite and |actual - expected| <= eps.
  Pre/Post:  Pure test helper.
---------------------------------------------------------------------------------------*/
static bool checkDoubleNear(double actual, double expected, double eps) {
    double diff = actual - expected;
    if (!isfinite(actual) || !isfinite(expected)) {
        return false;
    }
    if (diff < 0.0) {
        diff = -diff;
    }
    return (diff <= eps);
}

/*---------------------------------------------------------------------------------------
  Interface: static void testLayoutAndStack(int *total, int *failed)
  Function:  Verify compact Object/InterpreterState sizing and OperandStack
             push/pop/peek/requireOperands overflow and underflow boundaries.
  Parameters:
    - [in,out] total  : Cumulative assertion counter.
    - [in,out] failed : Cumulative failure counter.
  Return:    None (void).
---------------------------------------------------------------------------------------*/
static void testLayoutAndStack(int *total, int *failed) {
    InterpreterState st;
    const Object    *peeked;
    int              i;

    printf("[Info] sizeof(Object) = %u B, sizeof(InterpreterState) = %u B\n",
           (unsigned)sizeof(Object), (unsigned)sizeof(InterpreterState));

    (*total)++;
    if (sizeof(Object) > 300U || sizeof(InterpreterState) >= 160000U) {
        fprintf(stderr, "[FAIL] Struct sizes exceed compact target\n");
        (*failed)++;
    }

    initInterpreter(&st);

    (*total)++;
    if (requireOperands(&st, 1) != ERROR ||
        st.lastError != ERR_STACK_UNDERFLOW ||
        popOperand(&st) != ERROR ||
        st.lastError != ERR_STACK_UNDERFLOW ||
        st.operandStack.top != -1) {
        fprintf(stderr, "[FAIL] Stack empty underflow check\n");
        (*failed)++;
    }

    for (i = 0; i < MAX_OPERAND_STACK; ++i) {
        (*total)++;
        if (pushOperand(&st, makeNumber((double)i)) != OK) {
            fprintf(stderr, "[FAIL] Stack push #%d\n", i);
            (*failed)++;
        }
    }

    (*total)++;
    if (pushOperand(&st, makeNumber(999.0)) != ERROR ||
        st.lastError != ERR_STACK_OVERFLOW ||
        st.operandStack.top != MAX_OPERAND_STACK - 1) {
        fprintf(stderr, "[FAIL] Stack overflow guard\n");
        (*failed)++;
    }

    peeked = peekOperand(&st, 0);
    (*total)++;
    if (peeked != &st.operandStack.items[MAX_OPERAND_STACK - 1] ||
        peeked->type != TYPE_NUM ||
        !checkDoubleNear(peeked->data.numVal, (double)(MAX_OPERAND_STACK - 1), 1e-9) ||
        peekOperand(&st, 1) != &st.operandStack.items[MAX_OPERAND_STACK - 2]) {
        fprintf(stderr, "[FAIL] Zero-copy peekOperand check\n");
        (*failed)++;
    }

    /* LIFO: 맨 위 값을 확인한 뒤 pop, 마지막에 넣은 값부터 나와야 한다 */
    for (i = MAX_OPERAND_STACK - 1; i >= 0; --i) {
        (*total)++;
        if (!checkDoubleNear(peekOperand(&st, 0)->data.numVal, (double)i, 1e-9) ||
            popOperand(&st) != OK) {
            fprintf(stderr, "[FAIL] Stack LIFO pop #%d\n", i);
            (*failed)++;
        }
    }

    (*total)++;
    if (st.operandStack.top != -1) {
        fprintf(stderr, "[FAIL] Stack top after full drain (%d)\n", st.operandStack.top);
        (*failed)++;
    }

    destroyInterpreter(&st);
}

/*---------------------------------------------------------------------------------------
  Interface: static void testSystemDictAndHash(int *total, int *failed)
  Function:  Verify separate chaining collisions across systemDict (16 operators +
             quit + true/false = 19 entries) and Dictionary insert/lookup/free.
  Parameters:
    - [in,out] total  : Cumulative assertion counter.
    - [in,out] failed : Cumulative failure counter.
  Return:    None (void).
---------------------------------------------------------------------------------------*/
static void testSystemDictAndHash(int *total, int *failed) {
    InterpreterState st;
    Dictionary       testDict;
    Object           looked;
    int              b;
    int              maxChain = 0;
    int              nodeCount = 0;

    initInterpreter(&st);

    /* 비둘기집 원리 검증: 19개 시스템 항목 -> 13개 버킷 중 체인 길이 >= 2 버킷 존재 */
    for (b = 0; b < BUCKET_NUM; ++b) {
        int             len = 0;
        const DictNode *cur = st.systemDict.buckets[b];
        while (cur != NULL) {
            len++;
            nodeCount++;
            cur = cur->next;
        }
        if (len > maxChain) {
            maxChain = len;
        }
    }
    printf("[Info] systemDict entries = %d across %d buckets (max chain = %d)\n",
           nodeCount, BUCKET_NUM, maxChain);

    (*total)++;
    if (nodeCount != 19 || maxChain < 2 || maxChain > 4) {
        fprintf(stderr, "[FAIL] systemDict count (%d) or chain (%d) check\n",
                nodeCount, maxChain);
        (*failed)++;
    }

    /* systemDict 연산자·상수 조회 및 미정의 이름("y", "def", "fill") 거부 검증 */
    (*total)++;
    if (dictLookup(&st.systemDict, "add", &looked) != OK ||
        looked.type != TYPE_OPERATOR ||
        dictLookup(&st.systemDict, "true", &looked) != OK ||
        looked.type != TYPE_BOOL || !looked.data.boolVal ||
        dictLookup(&st.systemDict, "quit", &looked) != OK ||
        looked.type != TYPE_OPERATOR ||
        dictLookup(&st.systemDict, "def", &looked) != ERROR ||
        dictLookup(&st.systemDict, "fill", &looked) != ERROR) {
        fprintf(stderr, "[FAIL] systemDict lookup for operators + quit + true/false\n");
        (*failed)++;
    }

    (*total)++;
    if (runLine(&st, "y") != ERROR ||
        st.lastError != ERR_UNKNOWN_OPERATOR ||
        strcmp(st.offendingCommand, "y") != 0 ||
        runLine(&st, "/x 10 def") != ERROR ||
        st.lastError != ERR_UNKNOWN_OPERATOR ||
        strcmp(st.offendingCommand, "def") != 0 ||
        st.operandStack.top != 1) {
        fprintf(stderr, "[FAIL] Undefined operator rejection ('y' / 'def')\n");
        (*failed)++;
    }
    destroyInterpreter(&st);

    /* 독립 Dictionary의 동일 버킷 해시 충돌("a", "n") 삽입·체인 조회·미등록 키·해제 검증 */
    dictInit(&testDict);
    (*total)++;
    if (dictHash("a") != dictHash("n") ||
        dictInsert(&testDict, "a", makeNumber(11.0)) != OK ||
        dictInsert(&testDict, "n", makeNumber(22.0)) != OK ||
        dictLookup(&testDict, "a", &looked) != OK ||
        !checkDoubleNear(looked.data.numVal, 11.0, 1e-9) ||
        dictLookup(&testDict, "n", &looked) != OK ||
        !checkDoubleNear(looked.data.numVal, 22.0, 1e-9) ||
        dictLookup(&testDict, "b", &looked) != ERROR) {
        fprintf(stderr, "[FAIL] Separate-chaining hash collision insert/lookup\n");
        (*failed)++;
    }
    dictFree(&testDict);
    (*total)++;
    for (b = 0; b < BUCKET_NUM; ++b) {
        if (testDict.buckets[b] != NULL) {
            fprintf(stderr, "[FAIL] dictFree left non-NULL bucket #%d\n", b);
            (*failed)++;
            break;
        }
    }
}

/*---------------------------------------------------------------------------------------
  Interface: static void testArithmeticModule(int *total, int *failed)
  Function:  Verify Arithmetic module (5.2: add, sub, mul, div, TC-01, underflow,
             type mismatch, 0.0/-0.0 div-by-zero, and Inf overflow rejection).
  Parameters:
    - [in,out] total  : Cumulative assertion counter.
    - [in,out] failed : Cumulative failure counter.
  Return:    None (void).
---------------------------------------------------------------------------------------*/
static void testArithmeticModule(int *total, int *failed) {
    typedef struct {
        const char *expr;
        double      expected;
    } ArithCase;

    static const ArithCase kCases[] = {
        { "10 20 add",           30.0 },
        { "-5 0 add",            -5.0 },
        { "10 3 sub",             7.0 },
        { "3 10 sub",            -7.0 },
        { "6 7 mul",             42.0 },
        { "-2.5 -4 mul",         10.0 },
        { "10 2 div",             5.0 },
        { "7 2 div",              3.5 },
        { "10 3 sub 2 mul 4 div", 3.5 }
    };
    static const OperatorFn kOps[] = { opAdd, opSub, opMul, opDiv };
    InterpreterState        st;
    size_t                  i;

    for (i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i) {
        initInterpreter(&st);
        (*total)++;
        if (runLine(&st, kCases[i].expr) != OK ||
            st.operandStack.top != 0 ||
            st.operandStack.items[0].type != TYPE_NUM ||
            !checkDoubleNear(st.operandStack.items[0].data.numVal,
                             kCases[i].expected, 1e-9)) {
            fprintf(stderr, "[FAIL] Arithmetic case '%s'\n", kCases[i].expr);
            (*failed)++;
        }
        destroyInterpreter(&st);
    }

    for (i = 0; i < 4; ++i) {
        initInterpreter(&st);
        pushOperand(&st, makeNumber(5.0));
        (*total)++;
        if (kOps[i](&st) != ERROR ||
            st.lastError != ERR_STACK_UNDERFLOW ||
            st.operandStack.top != 0 ||
            !checkDoubleNear(st.operandStack.items[0].data.numVal, 5.0, 1e-9)) {
            fprintf(stderr, "[FAIL] Arithmetic underflow preservation #%u\n",
                    (unsigned)i);
            (*failed)++;
        }
        destroyInterpreter(&st);
    }

    initInterpreter(&st);
    pushOperand(&st, makeNumber(10.0));
    pushOperand(&st, makeBoolean(true));
    (*total)++;
    if (opAdd(&st) != ERROR ||
        st.lastError != ERR_TYPE_MISMATCH ||
        st.operandStack.top != 1 ||
        st.operandStack.items[1].type != TYPE_BOOL) {
        fprintf(stderr, "[FAIL] Arithmetic type mismatch preservation\n");
        (*failed)++;
    }
    destroyInterpreter(&st);

    initInterpreter(&st);
    pushOperand(&st, makeNumber(10.0));
    pushOperand(&st, makeNumber(-0.0));
    (*total)++;
    if (opDiv(&st) != ERROR ||
        st.lastError != ERR_DIV_ZERO ||
        st.operandStack.top != 1 ||
        !checkDoubleNear(st.operandStack.items[0].data.numVal, 10.0, 1e-9)) {
        fprintf(stderr, "[FAIL] Arithmetic division by zero preservation\n");
        (*failed)++;
    }
    destroyInterpreter(&st);

    initInterpreter(&st);
    pushOperand(&st, makeNumber(1e308));
    pushOperand(&st, makeNumber(10.0));
    (*total)++;
    if (opMul(&st) != ERROR ||
        st.lastError != ERR_UNDEFINED_RESULT ||
        st.operandStack.top != 1) {
        fprintf(stderr, "[FAIL] Arithmetic Inf overflow rejection\n");
        (*failed)++;
    }
    destroyInterpreter(&st);
}

/*---------------------------------------------------------------------------------------
  Interface: static void testComparisonModule(int *total, int *failed)
  Function:  Verify Comparison module (5.3: eq, gt, lt, type checks, and preservation).
  Parameters:
    - [in,out] total  : Cumulative assertion counter.
    - [in,out] failed : Cumulative failure counter.
  Return:    None (void).
---------------------------------------------------------------------------------------*/
static void testComparisonModule(int *total, int *failed) {
    typedef struct {
        const char *expr;
        bool        expected;
    } CmpCase;

    static const CmpCase kCases[] = {
        { "4 4 eq",        true  },
        { "4 5 eq",        false },
        { "true true eq",  true  },
        { "true false eq", false },
        { "/a /a eq",      true  },
        { "/a /b eq",      false },
        { "1 true eq",     false },
        { "1 /a eq",       false },
        { "3 2 gt",        true  },
        { "2 3 gt",        false },
        { "2 3 lt",        true  },
        { "3 2 lt",        false }
    };
    InterpreterState st;
    size_t           i;

    for (i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i) {
        initInterpreter(&st);
        (*total)++;
        if (runLine(&st, kCases[i].expr) != OK ||
            st.operandStack.top != 0 ||
            st.operandStack.items[0].type != TYPE_BOOL ||
            st.operandStack.items[0].data.boolVal != kCases[i].expected) {
            fprintf(stderr, "[FAIL] Comparison case '%s'\n", kCases[i].expr);
            (*failed)++;
        }
        destroyInterpreter(&st);
    }

    initInterpreter(&st);
    pushOperand(&st, makeNumber(1.0));
    pushOperand(&st, makeBoolean(true));
    (*total)++;
    if (opGt(&st) != ERROR ||
        st.lastError != ERR_TYPE_MISMATCH ||
        st.operandStack.top != 1) {
        fprintf(stderr, "[FAIL] Comparison gt mixed-type rejection\n");
        (*failed)++;
    }
    destroyInterpreter(&st);

    initInterpreter(&st);
    pushOperand(&st, makeLiteral("a"));
    pushOperand(&st, makeLiteral("b"));
    (*total)++;
    if (opLt(&st) != ERROR ||
        st.lastError != ERR_TYPE_MISMATCH ||
        st.operandStack.top != 1) {
        fprintf(stderr, "[FAIL] Comparison lt literal rejection\n");
        (*failed)++;
    }
    destroyInterpreter(&st);
}

/*---------------------------------------------------------------------------------------
  Interface: static void testStackModule(int *total, int *failed)
  Function:  Verify Stack module (5.4: pop, dup, exch, pstack, overflow, underflow).
  Parameters:
    - [in,out] total  : Cumulative assertion counter.
    - [in,out] failed : Cumulative failure counter.
  Return:    None (void).
---------------------------------------------------------------------------------------*/
static void testStackModule(int *total, int *failed) {
    InterpreterState st;
    int              i;

    initInterpreter(&st);
    (*total)++;
    if (runLine(&st, "1 2 exch dup pop") != OK ||
        st.operandStack.top != 1 ||
        !checkDoubleNear(st.operandStack.items[0].data.numVal, 2.0, 1e-9) ||
        !checkDoubleNear(st.operandStack.items[1].data.numVal, 1.0, 1e-9)) {
        fprintf(stderr, "[FAIL] Stack exch/dup/pop order\n");
        (*failed)++;
    }
    destroyInterpreter(&st);

    initInterpreter(&st);
    (*total)++;
    if (opPstack(&st) != OK ||
        st.operandStack.top != -1) {
        fprintf(stderr, "[FAIL] Stack empty pstack handling\n");
        (*failed)++;
    }
    destroyInterpreter(&st);

    initInterpreter(&st);
    for (i = 0; i < MAX_OPERAND_STACK; ++i) {
        pushOperand(&st, makeNumber((double)i));
    }
    (*total)++;
    if (opDup(&st) != ERROR ||
        st.lastError != ERR_STACK_OVERFLOW ||
        st.operandStack.top != MAX_OPERAND_STACK - 1) {
        fprintf(stderr, "[FAIL] Stack dup overflow code check\n");
        (*failed)++;
    }
    destroyInterpreter(&st);

    initInterpreter(&st);
    pushOperand(&st, makeNumber(7.0));
    (*total)++;
    if (opExch(&st) != ERROR ||
        st.lastError != ERR_STACK_UNDERFLOW ||
        st.operandStack.top != 0) {
        fprintf(stderr, "[FAIL] Stack exch underflow preservation\n");
        (*failed)++;
    }
    destroyInterpreter(&st);
}

/*---------------------------------------------------------------------------------------
  Interface: static void testGraphicsModule(int *total, int *failed)
  Function:  Verify Graphics module (5.7: newpath, moveto, lineto, stroke, showpage
             single-page recording, fill exclusion, nocurrentpoint, consecutive
             moveto replacement, vertex capacity guard, and prior stroke preservation).
  Parameters:
    - [in,out] total  : Cumulative assertion counter.
    - [in,out] failed : Cumulative failure counter.
  Return:    None (void).
---------------------------------------------------------------------------------------*/
static void testGraphicsModule(int *total, int *failed) {
    InterpreterState st;

    initInterpreter(&st);
    (*total)++;
    if (runLine(&st, "newpath 10 20 moveto 30 40 lineto stroke") != OK ||
        st.graphics.pointCount != 2 ||
        st.graphics.paintedCount != 2 ||
        !st.graphics.points[0].startsSubpath ||
        st.graphics.points[1].startsSubpath ||
        st.graphics.pageShown) {
        fprintf(stderr, "[FAIL] Graphics stroke commit\n");
        (*failed)++;
    }

    /* 다중 서브패스 stroke + showpage: pageShown == true, 미확정 경로 초기화 */
    (*total)++;
    if (runLine(&st, "newpath 100 100 moveto 200 100 lineto 200 200 moveto 300 300 lineto stroke showpage") != OK ||
        st.graphics.paintedCount != 6 ||
        st.graphics.pointCount != 6 ||
        !st.graphics.points[2].startsSubpath ||
        !st.graphics.points[4].startsSubpath ||
        !st.graphics.pageShown) {
        fprintf(stderr, "[FAIL] Graphics multi-subpath stroke & showpage\n");
        (*failed)++;
    }

    /* 범위 밖 연산자 fill은 systemDict 미등록 -> undefined(ERR_UNKNOWN_OPERATOR) */
    (*total)++;
    if (runLine(&st, "100 100 moveto 200 100 lineto 200 200 lineto fill") != ERROR ||
        st.lastError != ERR_UNKNOWN_OPERATOR ||
        strcmp(st.offendingCommand, "fill") != 0 ||
        st.graphics.paintedCount != 6 ||
        st.graphics.pointCount != 9) {
        fprintf(stderr, "[FAIL] Graphics fill exclusion check\n");
        (*failed)++;
    }

    /* 미확정 경로를 newpath로 폐기하면 기존 stroke(0..5)는 보존되고 현재점은 소멸 */
    (*total)++;
    if (runLine(&st, "newpath") != OK ||
        st.graphics.pointCount != 6 ||
        st.graphics.paintedCount != 6) {
        fprintf(stderr, "[FAIL] Graphics newpath rollback\n");
        (*failed)++;
    }

    /* 현재점 없음(showpage/newpath 이후)에 lineto -> nocurrentpoint, 피연산자 보존 */
    (*total)++;
    if (runLine(&st, "50 60 lineto") != ERROR ||
        st.lastError != ERR_NO_CURRENT_POINT ||
        st.operandStack.top != 1 ||
        st.graphics.pointCount != 6) {
        fprintf(stderr, "[FAIL] Graphics lineto without current point\n");
        (*failed)++;
    }
    st.operandStack.top = -1;

    /* 연속 moveto는 앞 moveto 점을 대체 (정점이 쌓이지 않음) */
    (*total)++;
    if (runLine(&st, "newpath 1 1 moveto 2 2 moveto") != OK ||
        st.graphics.pointCount != st.graphics.paintedCount + 1 ||
        !st.graphics.points[st.graphics.pointCount - 1].startsSubpath ||
        !checkDoubleNear(st.graphics.points[st.graphics.pointCount - 1].x, 2.0, 1e-9)) {
        fprintf(stderr, "[FAIL] Graphics consecutive moveto replacement\n");
        (*failed)++;
    }
    destroyInterpreter(&st);

    /* 정점 버퍼가 칠한 점으로 가득 찬 상태 (미확정 경로 없음) */
    initInterpreter(&st);
    st.graphics.pointCount   = MAX_PAGE_POINTS;
    st.graphics.paintedCount = MAX_PAGE_POINTS;
    pushOperand(&st, makeNumber(1.0));
    pushOperand(&st, makeNumber(2.0));
    (*total)++;
    if (opMoveTo(&st) != ERROR ||
        st.lastError != ERR_INPUT_LIMIT ||
        st.operandStack.top != 1) {
        fprintf(stderr, "[FAIL] Graphics vertex capacity guard\n");
        (*failed)++;
    }
    destroyInterpreter(&st);
}

/*---------------------------------------------------------------------------------------
  Interface: static void testParserAndIntegration(int *total, int *failed)
  Function:  Verify strict number parsing (rejecting hex/exp/nan/inf), '%' comments,
             '/literal', the empty literal '/', the '//' syntaxerror, delimiters
             '[' '(' '{', quit, overlong token limitcheck, unbounded line token
             streaming (>100 tokens), and stack overflow.
  Parameters:
    - [in,out] total  : Cumulative assertion counter.
    - [in,out] failed : Cumulative failure counter.
  Return:    None (void).
---------------------------------------------------------------------------------------*/
static void testParserAndIntegration(int *total, int *failed) {
    static const char *kBadNums[] = {
        "", "+", "-", ".", "-.", "10a", "0x10", "1e3", "nan", "inf"
    };
    InterpreterState st;
    char             longLine[1024];
    char             longTok[MAX_TOKEN_LENGTH + 4];
    size_t           i;
    size_t           off = 0;

    for (i = 0; i < sizeof(kBadNums) / sizeof(kBadNums[0]); ++i) {
        (*total)++;
        if (isValidNumber(kBadNums[i])) {
            fprintf(stderr, "[FAIL] isValidNumber accepted invalid '%s'\n", kBadNums[i]);
            (*failed)++;
        }
    }

    initInterpreter(&st);
    (*total)++;
    if (runLine(&st, "/ans 10 3 sub 2 mul 4 div dup 3.5 eq % trailing comment") != OK ||
        st.operandStack.top != 2 ||
        st.operandStack.items[0].type != TYPE_LITERAL ||
        strcmp(st.operandStack.items[0].data.strVal, "ans") != 0 ||
        st.operandStack.items[1].type != TYPE_NUM ||
        !checkDoubleNear(st.operandStack.items[1].data.numVal, 3.5, 1e-9) ||
        st.operandStack.items[2].type != TYPE_BOOL ||
        !st.operandStack.items[2].data.boolVal) {
        fprintf(stderr, "[FAIL] Cross-module expression test\n");
        (*failed)++;
    }
    destroyInterpreter(&st);

    /* 단독 '/'는 빈 이름 리터럴: "10 / add"는 10과 /를 쌓은 뒤 add에서 typecheck */
    initInterpreter(&st);
    (*total)++;
    if (runLine(&st, "10 / add") != ERROR ||
        st.lastError != ERR_TYPE_MISMATCH ||
        strcmp(st.offendingCommand, "add") != 0 ||
        st.operandStack.top != 1 ||
        st.operandStack.items[1].type != TYPE_LITERAL ||
        st.operandStack.items[1].data.strVal[0] != '\0') {
        fprintf(stderr, "[FAIL] Bare '/' empty literal\n");
        (*failed)++;
    }
    st.operandStack.top = -1;

    (*total)++;
    if (runLine(&st, "/ / eq") != OK ||
        st.operandStack.top != 0 ||
        st.operandStack.items[0].type != TYPE_BOOL ||
        !st.operandStack.items[0].data.boolVal) {
        fprintf(stderr, "[FAIL] Empty literal '/ / eq'\n");
        (*failed)++;
    }
    st.operandStack.top = -1;

    /* 즉시 평가 이름 '//name'은 이 부분집합에서 syntaxerror */
    (*total)++;
    if (runLine(&st, "//a") != ERROR ||
        st.lastError != ERR_SYNTAX ||
        strcmp(st.offendingCommand, "//") != 0 ||
        st.operandStack.top != -1 ||
        runLine(&st, "10 //a") != ERROR ||
        st.lastError != ERR_SYNTAX ||
        strcmp(st.offendingCommand, "//") != 0 ||
        st.operandStack.top != 0) {
        fprintf(stderr, "[FAIL] Immediate name '//' syntaxerror\n");
        (*failed)++;
    }
    st.operandStack.top = -1;

    /* 구분자: "[1 2]"는 '[' 이름에서 undefined, "1(abc)"는 1을 쌓은 뒤 '('에서
       syntaxerror (문자열은 이 부분집합 밖) */
    (*total)++;
    if (runLine(&st, "[1 2]") != ERROR ||
        st.lastError != ERR_UNKNOWN_OPERATOR ||
        strcmp(st.offendingCommand, "[") != 0 ||
        st.operandStack.top != -1 ||
        runLine(&st, "1(abc)") != ERROR ||
        st.lastError != ERR_SYNTAX ||
        strcmp(st.offendingCommand, "(") != 0 ||
        st.operandStack.top != 0) {
        fprintf(stderr, "[FAIL] Delimiters '[' and '('\n");
        (*failed)++;
    }
    st.operandStack.top = -1;

    /* quit: 앞 토큰은 실행, 뒤 토큰은 실행하지 않고 오류가 아닌 QUIT을 돌려준다 */
    (*total)++;
    if (runLine(&st, "1 2 add quit 5") != QUIT ||
        st.operandStack.top != 0 ||
        !checkDoubleNear(st.operandStack.items[0].data.numVal, 3.0, 1e-9)) {
        fprintf(stderr, "[FAIL] quit ends the line without error\n");
        (*failed)++;
    }
    st.operandStack.top = -1;

    (*total)++;
    if (runLine(&st, "{ add }") != ERROR ||
        st.lastError != ERR_SYNTAX ||
        strcmp(st.offendingCommand, "{") != 0 ||
        st.operandStack.top != -1) {
        fprintf(stderr, "[FAIL] Procedure brace syntaxerror\n");
        (*failed)++;
    }

    /* 단일 토큰 256자 이상 -> limitcheck */
    memset(longTok, 'a', MAX_TOKEN_LENGTH);
    longTok[MAX_TOKEN_LENGTH] = '\0';
    (*total)++;
    if (runLine(&st, longTok) != ERROR ||
        st.lastError != ERR_INPUT_LIMIT ||
        st.operandStack.top != -1) {
        fprintf(stderr, "[FAIL] Overlong token limitcheck\n");
        (*failed)++;
    }

    /* 스트리밍 실행: 한 줄 120토큰("1 pop " x 60)도 인위적 큐 제한 없이 정상 실행 */
    for (i = 0; i < 60; ++i) {
        memcpy(longLine + off, "1 pop ", 6);
        off += 6;
    }
    longLine[off] = '\0';
    (*total)++;
    if (runLine(&st, longLine) != OK || st.operandStack.top != -1) {
        fprintf(stderr, "[FAIL] Streaming >100 tokens on one line\n");
        (*failed)++;
    }

    /* 101개 연속 숫자 push -> stackoverflow */
    off = 0;
    for (i = 0; i <= (size_t)MAX_OPERAND_STACK; ++i) {
        longLine[off++] = '1';
        longLine[off++] = ' ';
    }
    longLine[off] = '\0';
    (*total)++;
    if (runLine(&st, longLine) != ERROR ||
        st.lastError != ERR_STACK_OVERFLOW ||
        st.operandStack.top != MAX_OPERAND_STACK - 1) {
        fprintf(stderr, "[FAIL] Stack overflow through streaming parser\n");
        (*failed)++;
    }
    destroyInterpreter(&st);
}

/*---------------------------------------------------------------------------------------
  Interface: static void testStandardReporting(int *total, int *failed)
  Function:  Verify PostScript-standard text output: "%.15g" number formatting,
             literal/boolean/operator forms, standard error names, and the
             OffendingCommand recorded for runtime and parse errors.
  Parameters:
    - [in,out] total  : Cumulative assertion counter.
    - [in,out] failed : Cumulative failure counter.
  Return:    None (void).
---------------------------------------------------------------------------------------*/
static void testStandardReporting(int *total, int *failed) {
    typedef struct {
        Object      value;
        const char *expected;
    } FormatCase;
    typedef struct {
        int         code;
        const char *expected;
    } NameCase;
    typedef struct {
        const char *line;
        int         code;
        const char *offending;
    } OffendCase;

    FormatCase kFormats[8];
    static const NameCase kNames[] = {
        { ERR_STACK_UNDERFLOW,  "stackunderflow"  },
        { ERR_STACK_OVERFLOW,   "stackoverflow"   },
        { ERR_TYPE_MISMATCH,    "typecheck"       },
        { ERR_DIV_ZERO,         "undefinedresult" },
        { ERR_UNDEFINED_RESULT, "undefinedresult" },
        { ERR_UNKNOWN_OPERATOR, "undefined"       },
        { ERR_INPUT_LIMIT,      "limitcheck"      },
        { ERR_SYNTAX,           "syntaxerror"     },
        { ERR_ALLOC,            "VMerror"         },
        { ERR_NO_CURRENT_POINT, "nocurrentpoint"  },
        { ERR_FILE_IO,          "ioerror"         }
    };
    static const OffendCase kOffends[] = {
        { "1 0 div",         ERR_DIV_ZERO,         "div"    },
        { "foo",             ERR_UNKNOWN_OPERATOR, "foo"    },
        { "add",             ERR_STACK_UNDERFLOW,  "add"    },
        { "true 1 add",      ERR_TYPE_MISMATCH,    "add"    },
        { "3 4 lineto",      ERR_NO_CURRENT_POINT, "lineto" }
    };
    InterpreterState st;
    char             text[MAX_TOKEN_LENGTH + 2];
    size_t           i;

    kFormats[0].value = makeNumber(1234567.0);   kFormats[0].expected = "1234567";
    kFormats[1].value = makeNumber(3.5);         kFormats[1].expected = "3.5";
    kFormats[2].value = makeNumber(-42.0);       kFormats[2].expected = "-42";
    kFormats[3].value = makeNumber(0.1 + 0.2);   kFormats[3].expected = "0.3";
    kFormats[4].value = makeBoolean(false);      kFormats[4].expected = "false";
    kFormats[5].value = makeLiteral("radius");   kFormats[5].expected = "/radius";
    kFormats[6].value = makeOperator(opAdd);     kFormats[6].expected = "--nostringval--";
    kFormats[7].value = makeNumber(-0.0);        kFormats[7].expected = "0";

    for (i = 0; i < sizeof(kFormats) / sizeof(kFormats[0]); ++i) {
        formatObject(&kFormats[i].value, text, sizeof(text));
        (*total)++;
        if (strcmp(text, kFormats[i].expected) != 0) {
            fprintf(stderr, "[FAIL] formatObject #%u gave '%s', expected '%s'\n",
                    (unsigned)i, text, kFormats[i].expected);
            (*failed)++;
        }
    }

    for (i = 0; i < sizeof(kNames) / sizeof(kNames[0]); ++i) {
        (*total)++;
        if (strcmp(psErrorName(kNames[i].code), kNames[i].expected) != 0) {
            fprintf(stderr, "[FAIL] psErrorName(%d) gave '%s'\n",
                    kNames[i].code, psErrorName(kNames[i].code));
            (*failed)++;
        }
    }

    for (i = 0; i < sizeof(kOffends) / sizeof(kOffends[0]); ++i) {
        initInterpreter(&st);
        (*total)++;
        if (runLine(&st, kOffends[i].line) != ERROR ||
            st.lastError != kOffends[i].code ||
            strcmp(st.offendingCommand, kOffends[i].offending) != 0) {
            fprintf(stderr, "[FAIL] OffendingCommand for '%s' gave %s / '%s'\n",
                    kOffends[i].line, psErrorName(st.lastError), st.offendingCommand);
            (*failed)++;
        }
        destroyInterpreter(&st);
    }
}

/*---------------------------------------------------------------------------------------
  Interface: static void testStreamStopOnError(int *total, int *failed)
  Function:  Verify file-mode job semantics through runStream(): a UTF-8 BOM is
             skipped, the job stops at the first error and reports its line number,
             later lines never run, the operand stack keeps its contents, a
             511-character line runs while a 512-character line raises limitcheck,
             a NUL byte is whitespace, quit ends the job without error, CR-only
             line endings work, CR followed by CRLF counts as two lines, and a 0x1A
             byte is an ordinary character (not end of file).
  Parameters:
    - [in,out] total  : Cumulative assertion counter.
    - [in,out] failed : Cumulative failure counter.
  Return:    None (void).
  Pre/Post:  Creates and deletes a scratch file in the current directory, opened in
             binary mode as runStream() requires.
---------------------------------------------------------------------------------------*/
static void testStreamStopOnError(int *total, int *failed) {
    static const char kTmpName[] = "mini_ps_selftest.tmp";
    static const char kProgram[] =
        "\xEF\xBB\xBF%!PS stop-on-error test\n"   /* 1: BOM + comment          */
        "1 2 add\n"                               /* 2: stack = 3              */
        "10 0 div\n"                              /* 3: undefinedresult here   */
        "999\n";                                  /* 4: must never run         */
    static const char kNulQuit[] = "1 \0 2\n3 quit 4\n5\n";
    InterpreterState st;
    FILE            *fp;
    int              errorLine = -1;
    int              rc;

    fp = fopen(kTmpName, "w+b");
    (*total)++;
    if (fp == NULL) {
        fprintf(stderr, "[FAIL] Cannot create scratch file %s\n", kTmpName);
        (*failed)++;
        return;
    }
    fputs(kProgram, fp);
    rewind(fp);

    initInterpreter(&st);
    rc = runStream(&st, fp, &errorLine);
    fclose(fp);
    remove(kTmpName);

    if (rc != ERROR ||
        errorLine != 3 ||
        st.lastError != ERR_DIV_ZERO ||
        strcmp(st.offendingCommand, "div") != 0 ||
        st.operandStack.top != 2 ||
        !checkDoubleNear(st.operandStack.items[0].data.numVal, 3.0, 1e-9) ||
        !checkDoubleNear(st.operandStack.items[1].data.numVal, 10.0, 1e-9) ||
        !checkDoubleNear(st.operandStack.items[2].data.numVal, 0.0, 1e-9)) {
        fprintf(stderr, "[FAIL] runStream stop-on-error (rc=%d, line=%d, top=%d)\n",
                rc, errorLine, st.operandStack.top);
        (*failed)++;
    }
    destroyInterpreter(&st);

    /* 줄 길이 경계: 511자는 실행, 512자는 limitcheck */
    fp = fopen(kTmpName, "w+b");
    (*total)++;
    if (fp == NULL) {
        fprintf(stderr, "[FAIL] Cannot create scratch file %s\n", kTmpName);
        (*failed)++;
        return;
    }
    fprintf(fp, "1%*s\n", MAX_INPUT_LINE_LENGTH - 2, "");   /* 1 + 510 spaces = 511 */
    fprintf(fp, "2%*s\n", MAX_INPUT_LINE_LENGTH - 1, "");   /* 2 + 511 spaces = 512 */
    rewind(fp);

    initInterpreter(&st);
    rc = runStream(&st, fp, &errorLine);
    fclose(fp);
    remove(kTmpName);

    if (rc != ERROR ||
        errorLine != 2 ||
        st.lastError != ERR_INPUT_LIMIT ||
        st.operandStack.top != 0 ||
        !checkDoubleNear(st.operandStack.items[0].data.numVal, 1.0, 1e-9)) {
        fprintf(stderr, "[FAIL] Line length boundary (rc=%d, line=%d, top=%d)\n",
                rc, errorLine, st.operandStack.top);
        (*failed)++;
    }
    destroyInterpreter(&st);

    /* NUL은 공백: "1 \0 2"는 1, 2 두 토큰. 2행의 quit에서 오류 없이 작업 종료 */
    fp = fopen(kTmpName, "w+b");
    (*total)++;
    if (fp == NULL) {
        fprintf(stderr, "[FAIL] Cannot create scratch file %s\n", kTmpName);
        (*failed)++;
        return;
    }
    fwrite(kNulQuit, 1, sizeof(kNulQuit) - 1, fp);   /* 가운데 NUL까지 그대로 기록 */
    rewind(fp);

    initInterpreter(&st);
    rc = runStream(&st, fp, &errorLine);
    fclose(fp);
    remove(kTmpName);

    if (rc != QUIT ||
        errorLine != 2 ||
        st.operandStack.top != 2 ||
        !checkDoubleNear(st.operandStack.items[0].data.numVal, 1.0, 1e-9) ||
        !checkDoubleNear(st.operandStack.items[1].data.numVal, 2.0, 1e-9) ||
        !checkDoubleNear(st.operandStack.items[2].data.numVal, 3.0, 1e-9)) {
        fprintf(stderr, "[FAIL] NUL whitespace and quit in a file (rc=%d, line=%d, top=%d)\n",
                rc, errorLine, st.operandStack.top);
        (*failed)++;
    }
    destroyInterpreter(&st);

    /* CR('\r') 단독 개행 파일에서도 '%' 주석 종료와 다음 줄 실행이 정상 동작 */
    fp = fopen(kTmpName, "w+b");
    (*total)++;
    if (fp == NULL) {
        fprintf(stderr, "[FAIL] Cannot create scratch file %s\n", kTmpName);
        (*failed)++;
        return;
    }
    fputs("% comment\r1 2 add\r", fp);
    rewind(fp);

    initInterpreter(&st);
    rc = runStream(&st, fp, &errorLine);
    fclose(fp);
    remove(kTmpName);

    if (rc != OK ||
        errorLine != 2 ||
        st.operandStack.top != 0 ||
        !checkDoubleNear(st.operandStack.items[0].data.numVal, 3.0, 1e-9)) {
        fprintf(stderr, "[FAIL] CR-only line ending handling (rc=%d, line=%d, top=%d)\n",
                rc, errorLine, st.operandStack.top);
        (*failed)++;
    }
    destroyInterpreter(&st);

    /* "1\r\r\n1 0 div\n": CR(1행) + 빈 CRLF(2행) + 오류(3행) -> Line 3 */
    fp = fopen(kTmpName, "w+b");
    (*total)++;
    if (fp == NULL) {
        fprintf(stderr, "[FAIL] Cannot create scratch file %s\n", kTmpName);
        (*failed)++;
        return;
    }
    fputs("1\r\r\n1 0 div\n", fp);
    rewind(fp);

    initInterpreter(&st);
    rc = runStream(&st, fp, &errorLine);
    fclose(fp);
    remove(kTmpName);

    if (rc != ERROR ||
        errorLine != 3 ||
        st.lastError != ERR_DIV_ZERO) {
        fprintf(stderr, "[FAIL] CR+CRLF line numbering (rc=%d, line=%d)\n",
                rc, errorLine);
        (*failed)++;
    }
    destroyInterpreter(&st);

    /* 0x1A(Ctrl-Z) 바이트는 텍스트 EOF가 아닌 일반 미정의 문자로 오류 보고 */
    fp = fopen(kTmpName, "w+b");
    (*total)++;
    if (fp == NULL) {
        fprintf(stderr, "[FAIL] Cannot create scratch file %s\n", kTmpName);
        (*failed)++;
        return;
    }
    fwrite("1 \x1A 2\n", 1, 6, fp);
    rewind(fp);

    initInterpreter(&st);
    rc = runStream(&st, fp, &errorLine);
    fclose(fp);
    remove(kTmpName);

    if (rc != ERROR ||
        errorLine != 1 ||
        st.lastError != ERR_UNKNOWN_OPERATOR) {
        fprintf(stderr, "[FAIL] 0x1A byte handling in binary stream (rc=%d, err=%d)\n",
                rc, st.lastError);
        (*failed)++;
    }
    destroyInterpreter(&st);
}

/*---------------------------------------------------------------------------------------
  Interface: int runSelfTests(void)
  Function:  Execute all self-test suites and print summary counts to stdout.
  Parameters:
    - None (void).
  Return:    OK (0) when 0 assertions fail; ERROR (-1) otherwise.
---------------------------------------------------------------------------------------*/
int runSelfTests(void) {
    int total  = 0;
    int failed = 0;

    printf("============================================================\n");
    printf("  Mini PostScript Interpreter Unified Self-Test Suite\n");
    printf("============================================================\n");

    testLayoutAndStack(&total, &failed);
    testSystemDictAndHash(&total, &failed);
    testArithmeticModule(&total, &failed);
    testComparisonModule(&total, &failed);
    testStackModule(&total, &failed);
    testGraphicsModule(&total, &failed);
    testParserAndIntegration(&total, &failed);
    testStandardReporting(&total, &failed);
    testStreamStopOnError(&total, &failed);

    printf("[Self-Tests] %d / %d assertions passed (%d failed)\n",
           total - failed, total, failed);
    return (failed == 0) ? OK : ERROR;
}
