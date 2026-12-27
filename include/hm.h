#ifndef HM_H
#define HM_H

#include "lexer.h"

#include <string.h>
#include <stdlib.h>

#define TABLE_SIZE 101

typedef struct Node Node;

struct Node {
    char key[TOKEN_IDENTIFIER_LENGTH];
    char value[TOKEN_IDENTIFIER_LENGTH];

    Node* next;
};

typedef struct {
    Node* buckets[TABLE_SIZE];
    int capacity;
} HashMap;

void HashMap_init(HashMap* map);
void HashMap_free(HashMap* map);

int HashMap_is_in(HashMap* map, const char* key);
int HashMap_put(HashMap* map, const char* key, const char* value);
int HashMap_get(HashMap* map, const char* key, char* in);

#endif