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

#include "interpreter.h"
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
