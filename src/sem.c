#include "../include/sem.h"
#include "../include/hm.h"
#include "../include/parser.h"

#include <stdlib.h>
#include <stdio.h>

static int var_counter = 1;

static Function* resolve_function(Function* c_function, HashMap* map);
static Declaration* resolve_declaration(Declaration* c_declaration, HashMap* map);
static Statement* resolve_statement(Statement* c_statement, HashMap* map);
static Expression* resolve_expression(Expression* c_expression, HashMap* map);

static void generate_unique_name(char* src, int size);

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
    
    BlockItemArray_init(&function->body);

    for(int i = 0; i < c_function->body.size; i++) {
        BlockItem* item = malloc(sizeof(BlockItem));
        if (item == NULL) {
            free_block_body(&function->body);
            free(function);
            return NULL;
        }

        item->type = c_function->body.arr[i]->type;

        switch(c_function->body.arr[i]->type) {
            case(BLOCKITEM_DECLARATION):
                item->d = resolve_declaration(c_function->body.arr[i]->d, map);
                if (item->d == NULL) {
                    free(item);
                    free_block_body(&function->body);
                    free(function);
                    return NULL;
                }

                break;
            
            case(BLOCKITEM_STATEMENT):
                item->s = resolve_statement(c_function->body.arr[i]->s, map);
                if (item->s == NULL) {
                    free(item);
                    free_block_body(&function->body);
                    free(function);
                    return NULL;
                }

                break;
        }

        if (BlockItemArray_append(&function->body, item)) {
            free_block_item(item);
            free_block_body(&function->body);
            free(function);
            return NULL;
        }
    }

    return function;
}

static Declaration* resolve_declaration(Declaration* c_declaration, HashMap* map) {
    // Allocate
    Declaration* declaration = malloc(sizeof(Declaration));
    if (declaration == NULL) return NULL;

    // Check if the declaration variable has already been declared
    if (HashMap_is_in(map, c_declaration->identfier)) {
        fprintf(stderr, "Error: Attempted duplicate declaration of variable '%s'\n", c_declaration->identfier);
        
        free(declaration);
        return NULL;
    }

    // Generate a unique name and put it in the map and copy it for the new declaration variable
    char unique_name[TOKEN_IDENTIFIER_LENGTH];

    strcpy(unique_name, c_declaration->identfier);
    generate_unique_name(unique_name, TOKEN_IDENTIFIER_LENGTH);
    
    HashMap_put(map, c_declaration->identfier, unique_name);

    strncpy(declaration->identfier, unique_name, TOKEN_IDENTIFIER_LENGTH);

    // If initializer exists resolve that
    if (c_declaration->init != NULL) {
        declaration->init = resolve_expression(c_declaration->init, map);
        if (declaration->init == NULL) {
            free(declaration);
            return NULL;
        }
    }
    else {
        declaration->init = NULL;
    }

    return declaration;
}

static Statement* resolve_statement(Statement* c_statement, HashMap* map) {
    // Allocate
    Statement* statement = malloc(sizeof(Statement));
    if (statement == NULL) return NULL;

    statement->type = c_statement->type;

    // Resolve further inside tree
    switch(c_statement->type) {
        case(STATEMENT_RETURN):
            statement->ret.value = resolve_expression(c_statement->ret.value, map);
            if (statement->ret.value == NULL) {
                free(statement);
                return NULL;
            }

            break;

        case(STATEMENT_EXPRESSION):
            statement->exp = resolve_expression(c_statement->exp, map);
            if (statement->exp == NULL) {
                free(statement);
                return NULL;
            }

            break;

        case(STATEMENT_NULL): break;
    }

    return statement;
}

static Expression* resolve_expression(Expression* c_expression, HashMap* map) {
    // Allocate
    Expression* exp = malloc(sizeof(Expression));
    if (exp == NULL) return NULL;

    exp->type = c_expression->type;

    switch(c_expression->type) {
        case(EXP_ASSIGNMENT):
            // Check if the lhs of assignment is a variable
            if (c_expression->assignment->lvalue->type != EXP_VAR) {
                fprintf(stderr, "Error: Can only assign to variable\n");

                free(exp);
                return NULL;
            }
            
            exp->assignment = malloc(sizeof(Assignment));
            if (exp->assignment == NULL) {
                free(exp);
                return NULL;
            }

            exp->assignment->lvalue = resolve_expression(c_expression->assignment->lvalue, map);
            if (exp->assignment->lvalue == NULL) {
                free(exp->assignment);
                free(exp);
                return NULL;
            }

            exp->assignment->rvalue = resolve_expression(c_expression->assignment->rvalue, map);
            if (exp->assignment->rvalue == NULL) {
                free_expression(exp->assignment->lvalue);
                free(exp->assignment);
                free(exp);
                return NULL;
            }

            break;

        case(EXP_VAR):
            // Check if a declared variable is used
            if (!HashMap_is_in(map,c_expression->identifier)) {
                fprintf(stderr, "Error: Use of undeclared variable '%s'\n", c_expression->identifier);
                free(exp);
                return NULL;
            }

            HashMap_get(map, c_expression->identifier, exp->identifier);

            break;

        case(EXP_CONST):
            exp->constant = c_expression->constant;
            break;
        
        case(EXP_BINOP):
            exp->binop = malloc(sizeof(Binop));
            if (exp->binop == NULL) {
                free(exp);
                return NULL;
            }

            exp->binop->type = c_expression->binop->type;

            exp->binop->lhs = resolve_expression(c_expression->binop->lhs, map);
            if (exp->binop->lhs == NULL) {
                free(exp->binop);
                free(exp);
                return NULL;
            }

            exp->binop->rhs = resolve_expression(c_expression->binop->rhs, map);
            if (exp->binop->rhs == NULL) {
                free_expression(exp->binop->lhs);
                free(exp->binop);
                free(exp);
                return NULL;
            }

            break;

        case(EXP_UNOP):
            exp->unop = malloc(sizeof(Unop));
            if (exp->unop == NULL) {
                free(exp);
                return NULL;
            }

            exp->unop->type = c_expression->unop->type;

            exp->unop->value = resolve_expression(c_expression->unop->value, map);
            if (exp->unop->value == NULL) {
                free(exp->unop);
                free(exp);
                return NULL;
            }

            break;
    }

    return exp;
}

static void generate_unique_name(char* src, int size) {
    char extra[14];
    snprintf(extra, sizeof(extra), ".%d", var_counter);
    snprintf(strlen(src) + src, size - strlen(src), "%s", extra);
    
    var_counter++;
}