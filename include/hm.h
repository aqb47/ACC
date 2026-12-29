#ifndef HM_H
#define HM_H

#include "lexer.h"

#include <string.h>
#include <stdlib.h>

#define TABLE_SIZE 101
#define ERR_VAL -1

typedef struct Node Node;

struct Node {
    char key[TOKEN_IDENTIFIER_LENGTH];

    int value; // increments each time another element is added to map

    Node* next;
};

typedef struct {
    Node* buckets[TABLE_SIZE];
    int size;
    int capacity;
} HashMap;

void HashMap_init(HashMap* map);
void HashMap_free(HashMap* map);

int HashMap_is_in(HashMap* map, const char* key);
int HashMap_put(HashMap* map, const char* key);
int HashMap_get_offset(HashMap* map, const char* key); 

#endif