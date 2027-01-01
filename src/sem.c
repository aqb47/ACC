#include "../include/sem.h"
#include "../include/hm.h"
#include "../include/parser.h"

#include <stdlib.h>
#include <stdio.h>

static Function* resolve_function(Function* c_function, HashMap* unresolved_map, HashMap* resolved_map);
static Declaration* resolve_declaration(Declaration* c_declaration, HashMap* unresolved_map, HashMap* resolved_map);
static Statement* resolve_statement(Statement* c_statement, HashMap* unresolved_map, HashMap* resolved_map);
static Expression* resolve_expression(Expression* c_expression, HashMap* unresolved_map, HashMap* resolved_map);

static int generate_unique_name(char* src, int num, int size);

Program* resolve_variables(Program* c_program, HashMap* unresolved_map, HashMap* resolved_map) {
    Program* program = malloc(sizeof(Program));
    if (program == NULL) {
        return NULL;
    }

    program->function = resolve_function(c_program->function, unresolved_map, resolved_map);
    if (program->function == NULL) {
        free(program);
        return NULL;
    }

    return program;
}

static Function* resolve_function(Function* c_function, HashMap* unresolved_map, HashMap* resolved_map) {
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
                item->d = resolve_declaration(c_function->body.arr[i]->d, unresolved_map, resolved_map);
                if (item->d == NULL) {
                    free(item);
                    free_block_body(&function->body);
                    free(function);
                    return NULL;
                }

                break;
            
            case(BLOCKITEM_STATEMENT):
                item->s = resolve_statement(c_function->body.arr[i]->s, unresolved_map, resolved_map);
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

static Declaration* resolve_declaration(Declaration* c_declaration, HashMap* unresolved_map, HashMap* resolved_map) {
    // Allocate
    Declaration* declaration = malloc(sizeof(Declaration));
    if (declaration == NULL) return NULL;

    // Check if the declaration variable has already been declared
    if (HashMap_is_in(unresolved_map, c_declaration->identifier)) {
        fprintf(stderr, "Error: Attempted duplicate declaration of variable '%s'\n", c_declaration->identifier);
        
        free(declaration);
        return NULL;
    }

    char unique_name[TOKEN_IDENTIFIER_LENGTH];
    strcpy(unique_name, c_declaration->identifier);

    // Put declaration variable in unresolved map
    HashMap_put(unresolved_map, c_declaration->identifier);

    // Generate unique variable name (this should only fail if the identifier is too long)
    if (generate_unique_name(unique_name, HashMap_get_offset(unresolved_map, c_declaration->identifier), TOKEN_IDENTIFIER_LENGTH)) {
        fprintf(stderr, "Error: Variable '%s' too long\n", c_declaration->identifier);

        free(declaration);
        return NULL;
    }

    // Put that in resolved map and copy it to new declaration identifier
    HashMap_put(resolved_map, unique_name);
    strncpy(declaration->identifier, unique_name, TOKEN_IDENTIFIER_LENGTH);

    // If initializer exists resolve that
    if (c_declaration->init != NULL) {
        declaration->init = resolve_expression(c_declaration->init, unresolved_map, resolved_map);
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

static Statement* resolve_statement(Statement* c_statement, HashMap* unresolved_map, HashMap* resolved_map) {
    // Allocate
    Statement* statement = malloc(sizeof(Statement));
    if (statement == NULL) return NULL;

    statement->type = c_statement->type;

    // Resolve further inside tree
    switch(c_statement->type) {
        case(STATEMENT_RETURN):
            statement->ret.value = resolve_expression(c_statement->ret.value, unresolved_map, resolved_map);
            if (statement->ret.value == NULL) {
                free(statement);
                return NULL;
            }

            break;

        case(STATEMENT_EXPRESSION):
            statement->exp = resolve_expression(c_statement->exp, unresolved_map, resolved_map);
            if (statement->exp == NULL) {
                free(statement);
                return NULL;
            }

            break;

        case(STATEMENT_IF):
            statement->if_statement.condition = resolve_expression(c_statement->if_statement.condition, unresolved_map, resolved_map);
            if (statement->if_statement.condition == NULL) {
                free(statement);
                return NULL;
            }

            statement->if_statement.then = resolve_statement(c_statement->if_statement.then, unresolved_map, resolved_map);
            if (statement->if_statement.then == NULL) {
                free_expression(statement->if_statement.condition);
                free(statement);
                return NULL;
            }

            if (c_statement->if_statement.else_statement != NULL) {
                statement->if_statement.else_statement = resolve_statement(c_statement->if_statement.else_statement, unresolved_map, resolved_map);
                if (statement->if_statement.else_statement == NULL) {
                    free_expression(statement->if_statement.condition);
                    free_statement(statement->if_statement.then);
                    free(statement);
                    return NULL;
                }
            }
            else {
                statement->if_statement.else_statement = NULL;
            }

            break;

        case(STATEMENT_NULL): break;
    }

    return statement;
}

static Expression* resolve_expression(Expression* c_expression, HashMap* unresolved_map, HashMap* resolved_map) {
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

            exp->assignment->lvalue = resolve_expression(c_expression->assignment->lvalue, unresolved_map, resolved_map);
            if (exp->assignment->lvalue == NULL) {
                free(exp->assignment);
                free(exp);
                return NULL;
            }

            exp->assignment->rvalue = resolve_expression(c_expression->assignment->rvalue, unresolved_map, resolved_map);
            if (exp->assignment->rvalue == NULL) {
                free_expression(exp->assignment->lvalue);
                free(exp->assignment);
                free(exp);
                return NULL;
            }

            break;

        case(EXP_VAR):
            // Check if a declared variable is used
            if (!HashMap_is_in(unresolved_map, c_expression->identifier)) {
                fprintf(stderr, "Error: Use of undeclared variable '%s'\n", c_expression->identifier);
                free(exp);
                return NULL;
            }

            // Get resolved variable name for that variable
            strcpy(exp->identifier, c_expression->identifier);
            generate_unique_name(exp->identifier, HashMap_get_offset(unresolved_map, c_expression->identifier), TOKEN_IDENTIFIER_LENGTH);

            break;

        case(EXP_CONST):
            exp->constant = c_expression->constant;
            break;

        case(EXP_CONDITIONAL):
            exp->conditional = malloc(sizeof(Conditional));
            if (exp->conditional == NULL) {
                free(exp);
                return NULL;
            }

            exp->conditional->condition = resolve_expression(c_expression->conditional->condition, unresolved_map, resolved_map);
            if (exp->conditional->condition == NULL) {
                free(exp->conditional);
                free(exp);
                return NULL;
            }

            exp->conditional->then = resolve_expression(c_expression->conditional->then, unresolved_map, resolved_map);
            if (exp->conditional->then == NULL) {
                free_expression(exp->conditional->condition);
                free(exp->conditional);
                free(exp);
                return NULL;
            }

            exp->conditional->else_exp = resolve_expression(c_expression->conditional->else_exp, unresolved_map, resolved_map);
            if (exp->conditional->else_exp == NULL) {
                free_expression(exp->conditional->then);
                free_expression(exp->conditional->condition);
                free(exp->conditional);
                free(exp);
                return NULL;
            }

            break;
        
        case(EXP_BINOP):
            exp->binop = malloc(sizeof(Binop));
            if (exp->binop == NULL) {
                free(exp);
                return NULL;
            }

            exp->binop->type = c_expression->binop->type;

            exp->binop->lhs = resolve_expression(c_expression->binop->lhs, unresolved_map, resolved_map);
            if (exp->binop->lhs == NULL) {
                free(exp->binop);
                free(exp);
                return NULL;
            }

            exp->binop->rhs = resolve_expression(c_expression->binop->rhs, unresolved_map, resolved_map);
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

            exp->unop->value = resolve_expression(c_expression->unop->value, unresolved_map, resolved_map);
            if (exp->unop->value == NULL) {
                free(exp->unop);
                free(exp);
                return NULL;
            }

            break;
    }

    return exp;
}

// Append a '.num' to string
static int generate_unique_name(char* src, int num, int size) {
    int len = strlen(src);
    if (len + MAX_VAR_EXTRA_IDENT_LENGTH > TOKEN_IDENTIFIER_LENGTH) return 1;

    char extra[MAX_VAR_EXTRA_IDENT_LENGTH];
    snprintf(extra, sizeof(extra), ".%d", num);
    snprintf(len + src, size - len, "%s", extra);

    return 0;
}