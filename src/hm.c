#include "../include/hm.h"

#include <stdlib.h>
#include <string.h>

// Prototypes
static unsigned int hash(const char* str, int buckets);

// djb2
static unsigned int hash(const char* str, int buckets) {
    unsigned int n = 5381;
    int c = (unsigned char) *str;

    while (c) {
        n = n * 33 + c;

        str++;
        c = (unsigned char) *str;
    }

    return n % buckets;
}

void HashMap_init(HashMap* map) {
    map->capacity = TABLE_SIZE;
    for (int i = 0; i < map->capacity; i++) map->buckets[i] = NULL;
}

void HashMap_free(HashMap* map) {
    for (int i = 0; i < map->capacity; i++) {
        Node* next;
        Node* cur = map->buckets[i];

        while (cur != NULL) {
            next = cur->next;
            free(cur);

            cur = next;
        }
    }
}

int HashMap_is_in(HashMap* map, const char* key) {
    int idx = hash(key, map->capacity);

    Node* cur = map->buckets[idx];

    while (cur != NULL) {
        if (strcmp(cur->key, key) == 0) return 1;
        cur = cur->next;
    }

    return 0;
}

int HashMap_put(HashMap* map, const char* key, const char* value) {
    if (HashMap_is_in(map, key)) return 1;

    int idx = hash(key, map->capacity);

    Node* new = malloc(sizeof(Node));
    if (new == NULL) return 2;

    strncpy(new->key, key, TOKEN_IDENTIFIER_LENGTH);
    strncpy(new->value, value, TOKEN_IDENTIFIER_LENGTH);
    new->key[TOKEN_IDENTIFIER_LENGTH - 1] = '\0';
    new->value[TOKEN_IDENTIFIER_LENGTH - 1] = '\0';

    new->next = map->buckets[idx];
    map->buckets[idx] = new;

    return 0;
}

int HashMap_get(HashMap* map, const char* key, char* in) {
    int idx = hash(key, map->capacity);
    Node* cur = map->buckets[idx];

    while (cur != NULL) {
        if (strcmp(cur->key, key) == 0) {
            strncpy(in, cur->value, TOKEN_IDENTIFIER_LENGTH);
            return 0;
        }

        cur = cur->next;
    }

    return 1;
}