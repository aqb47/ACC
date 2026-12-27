#include "../include/sem.h"
#include "../include/hm.h"
#include "../include/parser.h"

#include <stdlib.h>
#include <stdio.h>

static Function* resolve_function(Function* c_function, HashMap* map);
static Declaration* resolve_declaration(Declaration* c_declaration, HashMap* map);
static Statement* resolve_statement(Statement* c_statement, HashMap* map);
static Expression* resolve_expression(Expression* c_expression, HashMap* map);

Program* resolve_variables(Program* c_program, HashMap* map) {
    Program* program = malloc(sizeof(Program));
    if (program == NULL) {
        return NULL;
    }

    program->function = resolve_function(c_program->function, map);
    if (program->function == NULL) {
        free(program);
        return NULL;
    }

    return program;
}

static Function* resolve_function(Function* c_function, HashMap* map) {
    Function* function = malloc(sizeof(Function));
    if (function == NULL) {
        return NULL;
    }

    strncpy(function->name, c_function->name, TOKEN_IDENTIFIER_LENGTH);

    for(int i = 0; i < c_function->body.size; i++) {
        BlockItem* item = malloc(sizeof(BlockItem));
        if (item == NULL) {
            free_block_body(&function->body);
            return NULL;
        }

        item->type = c_function->body.arr[i]->type;

        switch(c_function->body.arr[i]->type) {
            case(BLOCKITEM_DECLARATION):
                item->d = resolve_declaration(c_function->body.arr[i]->d, map);
                if (item->d == NULL) {
                    free_block_item(item);
                    free_block_body(&function->body);
                    return NULL;
                }

                break;
            
            case(BLOCKITEM_STATEMENT):
                item->s = resolve_statement(c_function->body.arr[i]->s, map);
                if (item->s == NULL) {
                    free_block_item(item);
                    free_block_body(&function->body);
                    return NULL;
                }

                break;
        }

        if (BlockItemArray_append(&function->body, item)) {
            free_block_item(item);
            free_block_body(&function->body);
            return NULL;
        }
    }
}

static Declaration* resolve_declaration(Declaration* c_declaration, HashMap* map) {
    Declaration* declaration = malloc(sizeof(Declaration));
    if (declaration == NULL) return NULL;

    if (HashMap_is_in(map, c_declaration->identfier)) {
        fprintf("Error: Attempted duplicate declaration of variable '%s'\n", c_declaration->identfier);
        
        free(declaration);
        return NULL;
    }

    char unique_name[TOKEN_IDENTIFIER_LENGTH];
    make_temp(&unique_name, map);
    HashMap_put(map, unique_name);

    strncpy(declaration->identfier, unique_name, TOKEN_IDENTIFIER_LENGTH);

    if (c_declaration->init != NULL) {
        declaration->init = resolve_expression(c_declaration->init, map);
        if (declaration->init == NULL) {
            free(declaration);
            return NULL;
        }
    }

    return declaration;
}

static void make_temp(char* src, HashMap* map) {
    // TODO
}