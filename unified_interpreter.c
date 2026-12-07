/* Mini PostScript Interpreter - unified single-translation-unit build.
 * Each section identifies the member or integration responsibility.
 * Build this file alone; the original modules remain for contribution review.
 */

/* ==================== Shared runtime contract and public interfaces ==================== */
/*---------------------------------------------------------------------------------------
  File: interpreter.h
  Main Functions: Unified Shared Contract Header for Mini PostScript Interpreter
                  (OperandStack + Separate-Chaining HashTable + 16 Team Operators)
  Course: Advanced Data Structures (Prof. Lee Jong Yun)
  Authors: Hyoseok Oh, Zulfiqar Ali, Ghulam Muhammad, Akhtamov Azimjon
  Date: December 6, 2026
  Included sections: Capacity Limits, ErrorCode, ObjType/Object, OperandStack,
                     Chaining Dictionary, GraphicsState, InterpreterState,
                     Public Module APIs
  @Copyright by Chungbuk National University School of Computer Science
---------------------------------------------------------------------------------------*/

#ifndef INTERPRETER_H
#define INTERPRETER_H

#include <stdbool.h>
#include <stdio.h>

/* ======================================================================================
 * 1. 스택, 해시 테이블, 파서 및 그래픽 용량 상수 (#define)
 * ====================================================================================*/
#define MAX_OPERAND_STACK      100   /* OperandStack 최대 원소 개수                      */
#define BUCKET_NUM             13    /* 해시 사전(systemDict) 소수 버킷 수               */
#define MAX_TOKEN_LENGTH       256   /* 단일 토큰 또는 사전 키 최대 길이 (NUL 포함)      */
#define MAX_INPUT_LINE_LENGTH  512   /* 한 줄 입력 소스 최대 길이 (NUL 포함)             */

#define TOKEN_OK               1     /* nextToken(): 토큰 하나를 꺼냄                    */
#define TOKEN_END              0     /* nextToken(): 줄 끝 또는 '%' 주석 (음수는 오류)   */

#define MAX_PAGE_POINTS        4096  /* 한 페이지에 저장 가능한 최대 정점 수             */
#define GRAPHICS_PAGE_WIDTH    595   /* A4 페이지 가로 크기 (PostScript point)           */
#define GRAPHICS_PAGE_HEIGHT   842   /* A4 페이지 세로 크기 (PostScript point)           */

/* ======================================================================================
 * 2. 통합 상태 및 오류 코드 정의 (ErrorCode)
 *    출력 시 psErrorName()이 PostScript 표준 오류 이름(Red Book)으로 변환한다.
 *    state->lastError는 함수가 ERROR를 반환했을 때만 의미가 있다.
 * ====================================================================================*/
typedef enum {
    QUIT                   = 1,    /* quit 연산자: 작업을 정상 종료하라는 요청 (오류 아님) */
    OK                     = 0,    /* 정상 처리 완료                                    */
    ERROR                  = -1,   /* 일반 실패 (구체 원인은 state->lastError 참조)     */
    ERR_STACK_UNDERFLOW    = -2,   /* stackunderflow : 피연산자 부족                    */
    ERR_STACK_OVERFLOW     = -3,   /* stackoverflow  : OperandStack 100개 초과          */
    ERR_TYPE_MISMATCH      = -4,   /* typecheck      : 피연산자 타입 불일치             */
    ERR_DIV_ZERO           = -5,   /* undefinedresult: div의 제수가 0                   */
    ERR_UNKNOWN_OPERATOR   = -6,   /* undefined      : systemDict에 없는 이름           */
    ERR_INPUT_LIMIT        = -7,   /* limitcheck     : 줄·토큰·그래픽 정점 상한 초과    */
    ERR_WINDOW             = -8,   /* ioerror        : Win32 뷰어 창 생성/표시 실패     */
    ERR_UNDEFINED_RESULT   = -9,   /* undefinedresult: 연산 결과가 무한대 또는 NaN      */
    ERR_FILE_IO            = -10,  /* ioerror        : 스크립트 파일 읽기 실패          */
    ERR_ALLOC              = -11,  /* VMerror        : DictNode malloc 실패             */
    ERR_SYNTAX             = -12,  /* syntaxerror    : 지원하지 않는 '{' '}' '(' ')' '<' '>' '//' */
    ERR_NO_CURRENT_POINT   = -13   /* nocurrentpoint : 현재점 없이 lineto 실행          */
} ErrorCode;

/* ======================================================================================
 * 3. 런타임 객체, 스택, 체이닝 해시 사전 구조체 정의
 * ====================================================================================*/

struct InterpreterState;

/* 사전(systemDict)에 TYPE_OPERATOR 값으로 직접 저장되는 연산자 함수 포인터 타입 */
typedef int (*OperatorFn)(struct InterpreterState *state);

/* 런타임 객체 및 파서 토큰 타입 태그 */
typedef enum {
    TYPE_NUM,      /* IEEE 754 배정밀도 실수 (numVal 사용)                             */
    TYPE_BOOL,     /* 불리언 논리값 true / false (boolVal 사용)                        */
    TYPE_LITERAL,  /* '/'로 시작하는 리터럴 심볼 ('/' 제외한 strVal 저장)              */
    TYPE_NAME,     /* 실행 가능한 이름 또는 연산자 (strVal 저장)                       */
    TYPE_OPERATOR  /* systemDict에 등록되는 C 함수 포인터 객체 (opFn 사용)             */
} ObjType;

/* 태그 공용체 payload (가장 큰 멤버 strVal 256B가 크기를 결정) */
typedef union {
    double     numVal;                   /* type == TYPE_NUM 일 때 유효              */
    bool       boolVal;                  /* type == TYPE_BOOL 일 때 유효             */
    char       strVal[MAX_TOKEN_LENGTH]; /* TYPE_LITERAL / TYPE_NAME 일 때 유효      */
    OperatorFn opFn;                     /* type == TYPE_OPERATOR 일 때 유효         */
} ObjectData;

/* 인터프리터 전역에서 주고받는 단일 값 객체 (~264B) */
typedef struct {
    ObjType    type;                     /* 활성 공용체 멤버 구분 태그               */
    ObjectData data;                     /* 실제 값 데이터                           */
} Object;

/* [자료구조 1: Stack] 계산 피연산자 및 결과를 저장하는 배열 기반 LIFO 스택
 * 스택에는 TYPE_NUM, TYPE_BOOL, TYPE_LITERAL만 올라간다 (이름은 실행, 연산자는 호출) */
typedef struct {
    Object items[MAX_OPERAND_STACK];     /* 피연산자 저장 배열                       */
    int    top;                          /* 맨 위 원소 인덱스 (비어 있으면 -1)       */
} OperandStack;

/* [자료구조 2: HashTable (Separate Chaining)] 이름 -> Object 바인딩 노드 */
typedef struct DictNode {
    char             key[MAX_TOKEN_LENGTH]; /* 심볼 키                               */
    Object           value;                 /* 바인딩된 내장 연산자 또는 상수         */
    struct DictNode *next;                  /* 동일 버킷 내 다음 노드 포인터         */
} DictNode;

/* 소수 크기(13) 버킷과 개별 체이닝(단일 연결 리스트)으로 충돌을 해결하는 해시 사전 */
typedef struct {
    DictNode *buckets[BUCKET_NUM];       /* 각 버킷 체인의 헤드 포인터 배열          */
} Dictionary;

/* ======================================================================================
 * 4. 그래픽 경로 및 디스플레이 리스트 구조체 (5.7 Graphics)
 * ====================================================================================*/

/* 경로 상의 2D 정점 및 서브패스 시작 여부 */
typedef struct {
    double x;                            /* 수평 좌표 (pt)                           */
    double y;                            /* 수직 좌표 (pt, 좌하단 원점 기준)         */
    bool   startsSubpath;                /* true면 moveto로 시작한 새 서브패스         */
} GraphicsPoint;

/* 현재 열린 경로와 stroke로 확정된 단일 페이지 정점 버퍼
 * points[0 .. paintedCount-1]          = stroke로 확정된 선 정점
 * points[paintedCount .. pointCount-1] = 아직 칠하지 않은 현재 경로
 *   (현재점이 있다 <=> 현재 경로가 비어 있지 않다 <=> pointCount > paintedCount) */
typedef struct {
    GraphicsPoint points[MAX_PAGE_POINTS];  /* 전체 정점 버퍼 (선 그리기 전용)  */
    int           pointCount;               /* 저장된 총 정점 수 (미확정 포함)  */
    int           paintedCount;             /* stroke로 확정된 정점 끝 인덱스   */
    bool          pageShown;                /* showpage 호출 여부 (뷰어 표시용) */
} GraphicsState;

/* 인터프리터 전체 런타임 상태 (Stack + Chaining HashTable + Graphics) */
typedef struct InterpreterState {
    OperandStack  operandStack;          /* 피연산자 스택 (Stack)                    */
    Dictionary    systemDict;            /* 시스템 내장 연산자·상수 사전 (HashTable) */
    GraphicsState graphics;              /* 그래픽 경로 및 뷰어 디스플레이 리스트    */
    int           lastError;             /* 마지막 오류 ErrorCode (ERROR 반환 시 유효) */
    char          offendingCommand[MAX_TOKEN_LENGTH + 1]; /* 오류를 일으킨 토큰 */
} InterpreterState;

/* ======================================================================================
 * 5. 모듈별 공개 함수 원형 선언 (Module Public APIs)
 * ====================================================================================*/

/* [stack.c] 객체 생성자, OperandStack 연산, 객체 출력 형식 */
Object        makeNumber(double value);
Object        makeBoolean(bool value);
Object        makeLiteral(const char *name);
Object        makeName(const char *name);
Object        makeOperator(OperatorFn fn);
int           requireOperands(InterpreterState *state, int needed);
int           getTwoNumbers(InterpreterState *state, double *below, double *top);
int           pushOperand(InterpreterState *state, Object value);
int           popOperand(InterpreterState *state);
const Object *peekOperand(const InterpreterState *state, int offset);
void          formatObject(const Object *value, char *buf, size_t size);

/* [dict.c] 체이닝 해시 사전 연산 */
void          dictInit(Dictionary *dict);
int           dictHash(const char *key);
int           dictInsert(Dictionary *dict, const char *key, Object value);
int           dictLookup(const Dictionary *dict, const char *key, Object *out);
void          dictFree(Dictionary *dict);

/* [parser.c] 엄격한 10진수 검증 및 단일 패스 스트리밍 렉서 */
bool          isValidNumber(const char *str);
int           nextToken(const char *line, int *pos, Object *out);

/* [op_arithmetic.c] Hyoseok Oh (5.2): add, sub, mul, div */
int           opAdd(InterpreterState *state);
int           opSub(InterpreterState *state);
int           opMul(InterpreterState *state);
int           opDiv(InterpreterState *state);

/* [op_comparison.c] Zulfiqar Ali (5.3): eq, gt, lt */
int           opEq(InterpreterState *state);
int           opGt(InterpreterState *state);
int           opLt(InterpreterState *state);

/* [op_stack.c] Ghulam Muhammad (5.4): pop, dup, exch, pstack */
int           opPop(InterpreterState *state);
int           opDup(InterpreterState *state);
int           opExch(InterpreterState *state);
int           opPstack(InterpreterState *state);

/* [op_graphics.c] Akhtamov Azimjon (5.7): newpath, moveto, lineto, stroke, showpage */
int           opNewPath(InterpreterState *state);
int           opMoveTo(InterpreterState *state);
int           opLineTo(InterpreterState *state);
int           opStroke(InterpreterState *state);
int           opShowPage(InterpreterState *state);

/* [window.c] Akhtamov Azimjon (5.7): 단일 페이지 Win32 선 그리기 뷰어 */
int           viewerShow(const GraphicsState *graphics);

/* [engine.c] 상태 생명주기, 오류 이름 변환, 스트리밍 실행 엔진, 표준 오류 보고 */
int           initInterpreter(InterpreterState *state);
void          destroyInterpreter(InterpreterState *state);
const char   *psErrorName(int errorCode);
int           runLine(InterpreterState *state, const char *line);
int           runStream(InterpreterState *state, FILE *fp, int *lineNo);
int           runFile(const char *path);
int           runInteractive(void);

/* [tests/selftest.c] 통합 단위/기능 자가 검증 스위트 */
int           runSelfTests(void);

#endif /* INTERPRETER_H */

/* ==================== Ghulam Muhammad and Hyoseok Oh - shared operand stack and object formatting ==================== */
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

/* ==================== Team integration - separate-chaining system dictionary ==================== */
/*---------------------------------------------------------------------------------------
  File: dict.c
  Main Functions: Separate-Chaining Hash Dictionary (BUCKET_NUM = 13, per-step
                  h = (h*37+c) % 13 Hash) Using Singly Linked Lists (DictNode *next)
                  for O(1) Average Built-In Operator and Constant Lookup
  Course: Advanced Data Structures (Prof. Lee Jong Yun)
  Authors: Team Integration (Hyoseok Oh)
  Date: December 6, 2026
  Included functions: dictInit()
                      dictHash()
                      dictInsert()
                      dictLookup()
                      dictFree()
  @Copyright by Chungbuk National University School of Computer Science
---------------------------------------------------------------------------------------*/

#include <stdlib.h>
#include <string.h>

/*---------------------------------------------------------------------------------------
  Interface: void dictInit(Dictionary *dict)
  Function:  Initialize all BUCKET_NUM (13) bucket head pointers in dict to NULL.
  Parameters:
    - [out] dict : Pointer to Dictionary structure to initialize.
  Return:    None (void).
  Pre/Post:  Post: All buckets[0..BUCKET_NUM-1] == NULL.
---------------------------------------------------------------------------------------*/
void dictInit(Dictionary *dict) {
    int b;

    for (b = 0; b < BUCKET_NUM; ++b) {
        dict->buckets[b] = NULL;
    }
}

/*---------------------------------------------------------------------------------------
  Interface: int dictHash(const char *key)
  Function:  Compute division hash bucket index using per-step modular polynomial
             hash h = (h * 37 + c) % BUCKET_NUM (13).
  Parameters:
    - [in] key : NUL-terminated symbol key string.
  Return:    Bucket index in [0, BUCKET_NUM - 1].
  Pre/Post:  h stays below 13, so h * 37 + c <= 12 * 37 + 255 never overflows an int.
             37 mod 13 = 11 is a primitive root mod 13, which spreads keys evenly.
---------------------------------------------------------------------------------------*/
int dictHash(const char *key) {
    int h = 0;

    for (; *key != '\0'; key++) {
        h = (h * 37 + (unsigned char)*key) % BUCKET_NUM;
    }
    return h;
}

/*---------------------------------------------------------------------------------------
  Interface: int dictInsert(Dictionary *dict, const char *key, Object value)
  Function:  Insert (key -> value) by prepending a new DictNode to its bucket chain
             in O(1).
  Parameters:
    - [in,out] dict  : Target Dictionary.
    - [in]     key   : NUL-terminated symbol name (< MAX_TOKEN_LENGTH bytes).
    - [in]     value : Object value to store.
  Return:    OK (0) on success; ERROR (-1) if malloc fails.
  Pre/Post:  Keys are the fixed built-in names, registered once each, so no duplicate
             search is needed before inserting.
---------------------------------------------------------------------------------------*/
int dictInsert(Dictionary *dict, const char *key, Object value) {
    int       bucket = dictHash(key);
    DictNode *node   = malloc(sizeof(DictNode));

    if (node == NULL) {
        return ERROR;
    }
    strcpy(node->key, key);
    node->value           = value;
    node->next            = dict->buckets[bucket];
    dict->buckets[bucket] = node;
    return OK;
}

/*---------------------------------------------------------------------------------------
  Interface: int dictLookup(const Dictionary *dict, const char *key, Object *out)
  Function:  Walk the chain of key's bucket and copy the matching value to *out.
  Parameters:
    - [in]  dict : Read-only pointer to Dictionary to search.
    - [in]  key  : NUL-terminated symbol key to resolve.
    - [out] out  : Receives the bound Object when the key is found.
  Return:    OK (0) if key was found; ERROR (-1) if not found.
---------------------------------------------------------------------------------------*/
int dictLookup(const Dictionary *dict, const char *key, Object *out) {
    const DictNode *cur;

    for (cur = dict->buckets[dictHash(key)]; cur != NULL; cur = cur->next) {
        if (strcmp(cur->key, key) == 0) {
            *out = cur->value;
            return OK;
        }
    }
    return ERROR;
}

/*---------------------------------------------------------------------------------------
  Interface: void dictFree(Dictionary *dict)
  Function:  Free every chained DictNode in all BUCKET_NUM buckets and reset bucket
             heads to NULL.
  Parameters:
    - [in,out] dict : Dictionary whose dynamic memory should be released.
  Return:    None (void).
  Pre/Post:  Post: zero leaked nodes and all buckets[0..BUCKET_NUM-1] == NULL.
---------------------------------------------------------------------------------------*/
void dictFree(Dictionary *dict) {
    int b;

    for (b = 0; b < BUCKET_NUM; ++b) {
        DictNode *cur = dict->buckets[b];

        while (cur != NULL) {
            DictNode *next = cur->next;
            free(cur);
            cur = next;
        }
        dict->buckets[b] = NULL;
    }
}

/* ==================== Team integration - streaming PostScript lexer ==================== */
/*---------------------------------------------------------------------------------------
  File: parser.c
  Main Functions: Single-Pass Streaming PostScript Lexer (No Queue, No strtok()),
                  Strict Decimal Validation, '%' Comment Stripping, '/literal'
                  Token Extraction, and Standard Delimiters ( ) < > [ ] { } / %
  Course: Advanced Data Structures (Prof. Lee Jong Yun)
  Authors: Hyoseok Oh, Team Integration
  Date: December 7, 2026
  Included functions: isDelimiter()      [static]
                      isValidNumber()
                      nextToken()
  @Copyright by Chungbuk National University School of Computer Science
---------------------------------------------------------------------------------------*/

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/*---------------------------------------------------------------------------------------
  Interface: static bool isDelimiter(int ch)
  Function:  Determine whether character ch ends an ordinary PostScript token.
  Parameters:
    - [in] ch : Unsigned character value or '\0' terminator to inspect.
  Return:    true if ch is '\0', whitespace, or one of the PostScript delimiters
             ( ) < > [ ] { } / %; false otherwise.
---------------------------------------------------------------------------------------*/
static bool isDelimiter(int ch) {
    return ch == '\0' || isspace(ch) || strchr("()<>[]{}/%", ch) != NULL;
}

/*---------------------------------------------------------------------------------------
  Interface: bool isValidNumber(const char *str)
  Function:  Strictly verify that str matches optional [+-], ASCII digits, and at most
             one decimal point, rejecting hex, scientific notation, NaN, and Inf.
  Parameters:
    - [in] str : Candidate NUL-terminated token string.
  Return:    true if str forms a valid strict decimal number; false otherwise.
  Pre/Post:  Rejects "", "+", "-", ".", "-.", "10a", "0x10", "1e3", "nan", "inf".
---------------------------------------------------------------------------------------*/
bool isValidNumber(const char *str) {
    int i          = 0;
    int digitCount = 0;
    int dotCount   = 0;

    /* 선택적 선행 부호('+' 또는 '-')는 첫 글자 1회만 허용 */
    if (str[0] == '+' || str[0] == '-') {
        i = 1;
    }
    for (; str[i] != '\0'; i++) {
        if (isdigit((unsigned char)str[i])) {
            digitCount++;
        } else if (str[i] == '.' && dotCount == 0) {
            dotCount++;
        } else {
            return false;
        }
    }
    return (digitCount > 0);
}

/*---------------------------------------------------------------------------------------
  Interface: int nextToken(const char *line, int *pos, Object *out)
  Function:  Scan the next PostScript token starting at line[*pos] in a single
             non-mutating pass, skip whitespace and '%' comments, and classify it as
             TYPE_LITERAL, TYPE_NUM, or TYPE_NAME.
  Parameters:
    - [in]     line : Read-only NUL-terminated PostScript source line.
    - [in,out] pos  : Current scan offset in line; advanced past the extracted token.
    - [out]    out  : Receives the token on TOKEN_OK, or a TYPE_NAME holding the
                      offending text on a lexical error.
  Return:    TOKEN_OK (1) when a token was extracted ('[' and ']' are one-character
             names, '/' alone is the empty literal); TOKEN_END (0) at end of line or
             a '%' comment; ERR_SYNTAX ('{', '}', '(', ')', '<', '>', '//':
             procedure, string, and immediately-evaluated syntax outside this subset)
             or ERR_INPUT_LIMIT (token of MAX_TOKEN_LENGTH characters or more) on a
             lexical error.
  Pre/Post:  Does not touch any interpreter state.
---------------------------------------------------------------------------------------*/
int nextToken(const char *line, int *pos, Object *out) {
    char tokBuf[MAX_TOKEN_LENGTH];
    int  p   = *pos;
    int  len = 0;
    bool isLiteral;

    while (isspace((unsigned char)line[p])) {
        p++;
    }
    if (line[p] == '\0' || line[p] == '%') {
        return TOKEN_END;
    }
    if (strchr("[]{}()<>", line[p]) != NULL) {
        /* 한 글자 자체가 토큰: [ ]는 이름(이 사전에 없어 undefined),
           { } ( ) < >는 프로시저·문자열 문법이라 이 부분집합에서는 구문 오류 */
        char text[2] = { line[p], '\0' };

        *out = makeName(text);
        *pos = p + 1;
        return (line[p] == '[' || line[p] == ']') ? TOKEN_OK : ERR_SYNTAX;
    }

    if (line[p] == '/' && line[p + 1] == '/') {
        /* //name 즉시 평가 문법은 이 부분집합에서 지원하지 않으므로 구문 오류 */
        *out = makeName("//");
        return ERR_SYNTAX;
    }

    /* '/name'은 리터럴, 나머지는 숫자 또는 실행 이름: 같은 루프로 글자를 모은다 */
    isLiteral = (line[p] == '/');
    if (isLiteral) {
        p++;
    }
    while (!isDelimiter((unsigned char)line[p])) {
        if (len == MAX_TOKEN_LENGTH - 1) {
            tokBuf[len] = '\0';
            *out = makeName(tokBuf);
            return ERR_INPUT_LIMIT;
        }
        tokBuf[len++] = line[p++];
    }
    tokBuf[len] = '\0';
    *pos = p;

    if (isLiteral) {
        *out = makeLiteral(tokBuf);        /* 단독 '/'는 빈 이름 리터럴 */
    } else if (isValidNumber(tokBuf)) {
        /* 255자 이하 10진수는 항상 유한한 double이므로 strtod는 실패하지 않는다 */
        *out = makeNumber(strtod(tokBuf, NULL));
    } else {
        *out = makeName(tokBuf);
    }
    return TOKEN_OK;
}

/* ==================== Hyoseok Oh - SRS 5.2 arithmetic operators ==================== */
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

/* ==================== Zulfiqar Ali - SRS 5.3 comparison operators ==================== */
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

/* ==================== Ghulam Muhammad - SRS 5.4 stack and output operators ==================== */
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

/* ==================== Akhtamov Azimjon - SRS 5.7 graphics path operators ==================== */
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

/* ==================== Team integration - runtime, evaluator, REPL and script runner ==================== */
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

/* ==================== Akhtamov Azimjon - Windows GDI graphics viewer ==================== */
/*---------------------------------------------------------------------------------------
  File: window.c
  Main Functions: Win32 GDI Single-Page PostScript Stroke Viewer (A4 Ratio Sheet,
                  Flicker-Free Double Buffering, Esc to Close), with a GRAPHICS_HEADLESS
                  Non-Blocking Stub Mode
  Course: Advanced Data Structures (Prof. Lee Jong Yun)
  Owner: Akhtamov Azimjon
  Date: December 7, 2026
  Included functions: screenCoordinate()  [static, Win32]
                      drawPage()          [static, Win32]
                      viewerProc()        [static, Win32]
                      viewerShow()        [public]
  @Copyright by Chungbuk National University School of Computer Science
---------------------------------------------------------------------------------------*/

#if defined(_WIN32) && !defined(GRAPHICS_HEADLESS)

/* windows.h의 ERROR 매크로(0)와 interpreter.h의 ERROR(-1) 충돌 방지 */
#include <windows.h>
#undef ERROR

/*---------------------------------------------------------------------------------------
  Interface: static int screenCoordinate(double value)
  Function:  Clamp a floating-point screen coordinate cleanly into safe Win32 GDI range.
  Parameters:
    - [in] value : Computed device pixel coordinate.
  Return:    Clamped integer pixel coordinate inside [-1000000, 1000000].
  Pre/Post:  Prevents signed integer overflow during extreme coordinate rendering.
---------------------------------------------------------------------------------------*/
static int screenCoordinate(double value) {
    if (value < -1000000.0) {
        return -1000000;
    }
    if (value > 1000000.0) {
        return 1000000;
    }
    return (int)value;
}

/*---------------------------------------------------------------------------------------
  Interface: static void drawPage(HDC dc, const RECT *client,
                                  const GraphicsState *graphics)
  Function:  Render the single A4 sheet using Azimjon's retained-stroke viewer layout
             and PostScript bottom-left coordinates (y upwards).
  Parameters:
    - [in,out] dc       : Target Win32 GDI device context (off-screen buffer).
    - [in]     client   : Client area bounds of the viewer window.
    - [in]     graphics : Read-only GraphicsState holding stroked vertices.
  Return:    None (void).
  Pre/Post:  Draws only committed points[0 .. paintedCount - 1]; pending points are
             ignored and clipping keeps all lines inside the A4 sheet.
---------------------------------------------------------------------------------------*/
static void drawPage(HDC dc, const RECT *client, const GraphicsState *graphics) {
    static const char kHint[] = "PostScript graphics - Esc or close window to return to terminal";
    double scaleX = (client->right - client->left - 40) / (double)GRAPHICS_PAGE_WIDTH;
    double scaleY = (client->bottom - client->top - 60) / (double)GRAPHICS_PAGE_HEIGHT;
    double scale  = (scaleX < scaleY) ? scaleX : scaleY;
    RECT   page;
    int    pageW;
    int    pageH;
    int    saved;
    int    i;

    FillRect(dc, client, (HBRUSH)GetStockObject(LTGRAY_BRUSH));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(30, 30, 30));
    SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    TextOutA(dc, 12, 8, kHint, (int)sizeof(kHint) - 1);

    if (scale <= 0.0) {
        return;
    }
    pageW       = (int)(GRAPHICS_PAGE_WIDTH * scale);
    pageH       = (int)(GRAPHICS_PAGE_HEIGHT * scale);
    page.left   = (client->right - pageW) / 2;
    page.top    = 30;
    page.right  = page.left + pageW;
    page.bottom = page.top + pageH;

    FillRect(dc, &page, (HBRUSH)GetStockObject(WHITE_BRUSH));
    FrameRect(dc, &page, (HBRUSH)GetStockObject(GRAY_BRUSH));

    saved = SaveDC(dc);
    if (saved == 0) {
        return;
    }
    IntersectClipRect(dc, page.left + 1, page.top + 1, page.right - 1, page.bottom - 1);
    SelectObject(dc, GetStockObject(BLACK_PEN));

    for (i = 0; i < graphics->paintedCount; ++i) {
        const GraphicsPoint *point = &graphics->points[i];
        int x = screenCoordinate(page.left + point->x * scale);
        int y = screenCoordinate(page.bottom - point->y * scale);

        if (point->startsSubpath) {
            MoveToEx(dc, x, y, NULL);
        } else {
            LineTo(dc, x, y);
        }
    }
    RestoreDC(dc, saved);
}

/*---------------------------------------------------------------------------------------
  Interface: static LRESULT CALLBACK viewerProc(HWND window, UINT message,
                                                WPARAM wParam, LPARAM lParam)
  Function:  Win32 window procedure: stores the GraphicsState pointer, paints through
             an off-screen buffer (no flicker), and closes cleanly on Esc or close.
  Parameters:
    - [in] window : Window handle.
    - [in] message: Win32 message identifier.
    - [in] wParam : Additional message parameter.
    - [in] lParam : Additional message parameter (CREATESTRUCTA* on WM_NCCREATE).
  Return:    Message processing status LRESULT.
  Pre/Post:  GraphicsState* lives in GWLP_USERDATA for the lifetime of the window.
---------------------------------------------------------------------------------------*/
static LRESULT CALLBACK viewerProc(HWND window, UINT message,
                                   WPARAM wParam, LPARAM lParam) {
    const GraphicsState *graphics = (const GraphicsState *)GetWindowLongPtrA(window, GWLP_USERDATA);

    switch (message) {
    case WM_NCCREATE: {
        const CREATESTRUCTA *creation = (const CREATESTRUCTA *)lParam;
        SetWindowLongPtrA(window, GWLP_USERDATA, (LONG_PTR)creation->lpCreateParams);
        return DefWindowProcA(window, message, wParam, lParam);
    }
    case WM_ERASEBKGND:
        return 1;   /* WM_PAINT가 전체를 다시 그리므로 배경 지우기 생략 */
    case WM_PAINT: {
        PAINTSTRUCT paint;
        RECT        client;
        HDC         dc = BeginPaint(window, &paint);
        HDC         mem;
        HBITMAP     bitmap;
        HGDIOBJ     oldBitmap;

        GetClientRect(window, &client);
        mem    = CreateCompatibleDC(dc);
        bitmap = CreateCompatibleBitmap(dc, client.right, client.bottom);
        if (mem != NULL && bitmap != NULL) {
            oldBitmap = SelectObject(mem, bitmap);
            if (graphics != NULL) {
                drawPage(mem, &client, graphics);
            }
            BitBlt(dc, 0, 0, client.right, client.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, oldBitmap);
        } else if (graphics != NULL) {
            drawPage(dc, &client, graphics);
        }
        if (bitmap != NULL) {
            DeleteObject(bitmap);
        }
        if (mem != NULL) {
            DeleteDC(mem);
        }
        EndPaint(window, &paint);
        return 0;
    }
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            DestroyWindow(window);
            return 0;
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcA(window, message, wParam, lParam);
}

/*---------------------------------------------------------------------------------------
  Interface: int viewerShow(const GraphicsState *graphics)
  Function:  Open the modal graphics viewer window on the rendered A4 page and run its
             message loop until the user closes the window (Esc or close button).
  Parameters:
    - [in] graphics : Read-only GraphicsState holding stroked vertices.
  Return:    OK (0) after the window closes; ERROR (-1) if graphics is NULL or the
             window cannot be created.
---------------------------------------------------------------------------------------*/
int viewerShow(const GraphicsState *graphics) {
    const char  className[] = "MiniPostScriptGraphicsViewer";
    HINSTANCE   instance    = GetModuleHandleA(NULL);
    WNDCLASSEXA wc          = { 0 };
    RECT        work;
    HWND        window;
    MSG         message;
    int         height      = 940;
    int         width;

    if (graphics == NULL) {
        return ERROR;
    }

    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = viewerProc;
    wc.hInstance     = instance;
    wc.hCursor       = LoadCursorA(NULL, IDC_ARROW);
    wc.lpszClassName = className;

    if (RegisterClassExA(&wc) == 0 &&
        GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return ERROR;
    }

    /* 작업 영역(작업 표시줄 제외) 높이에 맞춰 A4 비율 창 크기 결정 */
    if (SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0)) {
        int avail = (work.bottom - work.top) - 20;
        if (avail > 300 && avail < height) {
            height = avail;
        }
    }
    width = (int)((height - 100) * GRAPHICS_PAGE_WIDTH / (double)GRAPHICS_PAGE_HEIGHT) + 60;

    window = CreateWindowExA(0, className, "Mini PostScript - Graphics",
                             WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                             width, height, NULL, NULL, instance, (LPVOID)graphics);
    if (window == NULL) {
        return ERROR;
    }

    ShowWindow(window, SW_SHOWNORMAL);
    SetForegroundWindow(window);
    UpdateWindow(window);

    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return OK;
}

#else


/*---------------------------------------------------------------------------------------
  Interface: int viewerShow(const GraphicsState *graphics)
  Function:  Headless / non-Windows fallback stub for viewerShow().
  Parameters:
    - [in] graphics : Read-only pointer to GraphicsState (unused in stub).
  Return:    OK (0) when compiled with GRAPHICS_HEADLESS; ERROR (-1) otherwise.
  Pre/Post:  Allows non-blocking execution of automated test suites.
---------------------------------------------------------------------------------------*/
int viewerShow(const GraphicsState *graphics) {
    (void)graphics;
#ifdef GRAPHICS_HEADLESS
    return OK;
#else
    return ERROR;
#endif
}

#endif

/* ==================== Team integration - unified self-test suite ==================== */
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

/* ==================== Team integration - command-line entry point ==================== */

#include <stdio.h>
#include <string.h>

static void printUsage(const char *program)
{
    fprintf(stderr,
            "Usage: %s [--help | --test | <script.ps>]\n"
            "Run without arguments for the interactive interpreter.\n",
            program);
}

int main(int argc, char *argv[])
{
    if (argc == 1) {
        return runInteractive();
    }

    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        printUsage(argv[0]);
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "--test") == 0) {
        return runSelfTests() == OK ? 0 : 1;
    }
    if (argc == 2) {
        return runFile(argv[1]) == OK ? 0 : 1;
    }

    printUsage(argv[0]);
    return 2;
}
