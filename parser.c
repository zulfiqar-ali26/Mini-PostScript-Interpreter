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

#include "interpreter.h"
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
