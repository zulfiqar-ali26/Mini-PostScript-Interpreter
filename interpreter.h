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
