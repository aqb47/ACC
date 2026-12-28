#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../include/tac.h"
#include "../include/da.h"
#include "../include/lexer.h"
#include "../include/parser.h"
#include "../include/hm.h"

static int temp_var_count = 0;
static int and_label_count = 0;
static int or_label_count = 0;

// Prototypes
static TacFunction* get_tac_function(Function* c_function, HashMap* var_map);
static int get_tac_instructions_from_body(TacInstructionArray* instructions, BlockItemArray* c_body, HashMap* var_map);
static int get_tac_instructions_from_statement(TacInstructionArray* instructions, Statement* c_statement, HashMap* var_map);

static TacVal emit_tac(TacInstructionArray* instructions, Expression* c_exp, HashMap* var_map);
static TacVal emit_and(TacInstructionArray* instructions, Expression* c_exp_1, Expression* c_exp_2, HashMap* var_map);
static TacVal emit_or(TacInstructionArray* instructions, Expression* c_exp_1, Expression* c_exp_2, HashMap* var_map);

static int fix_no_return(TacInstructionArray* instructions);

static void generate_temp_name(TacVal* dst_tacval, HashMap* resolved_map);

static void pretty_print_tac_instructions(TacInstructionArray instructions);
static void pretty_print_tac_val(TacVal val);

void free_tac_ast(TacProgram* program) {
    free(program->function->instructions.arr);
    free(program->function);
    free(program);
}

// Generate temporary destination variable name sequentially in form tmp.0, tmp.1, tmp.2 ... and put it inside the input variable
static void generate_temp_name(TacVal* dst_tacval, HashMap* resolved_map) {
    // Follow format
    char declared_var[TOKEN_IDENTIFIER_LENGTH];
    sprintf(declared_var, "tmp.%d", temp_var_count);
    
    // If we have a user-defined 'tmp' variable we need to check if generated temporary variable name conflicts with it
    while (HashMap_is_in(resolved_map, declared_var)) {
        temp_var_count++;
        sprintf(declared_var, "tmp.%d", temp_var_count);
    }

    strcpy(dst_tacval->name, declared_var);
    HashMap_put(resolved_map, dst_tacval->name);
    temp_var_count++;
}

TacProgram* get_tac_ast(Program* c_ast, HashMap* var_map) {
    // Allocate
    TacProgram* program = malloc(sizeof(TacProgram));
    if (program == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for TAC program\n");
        
        return NULL;
    }

    // Get function
    program->function = get_tac_function(c_ast->function, var_map);
    if (program->function == NULL) {
        free(program);
        return NULL;
    }

    return program;
}

static TacFunction* get_tac_function(Function* c_function, HashMap* var_map) {
    // Allocate
    TacFunction* function = malloc(sizeof(TacFunction));
    if (function == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for TAC function\n");

        return NULL;
    }

    // Get name of function
    strncpy(function->name, c_function->name, TOKEN_IDENTIFIER_LENGTH);

    // Get body
    if (get_tac_instructions_from_body(&function->instructions, &c_function->body, var_map)) {
        free(function);
        return NULL;
    }

    // Check if the function has a return statement
    if (fix_no_return(&function->instructions)) {
        free(function->instructions.arr);
        free(function);
        return NULL;
    }

    return function;
}

static int get_tac_instructions_from_body(TacInstructionArray* instructions, BlockItemArray* c_body, HashMap* var_map) {
    // Initialize instructions
    if (TacInstructionArray_init(instructions)) {
        fprintf(stderr, "Error: Could not allocate memory for TAC instructions\n");

        return 1;
    }

    // Iterate through block items
    for (int i = 0; i < c_body->size; i++) {
        switch(c_body->arr[i]->type) {
            case(BLOCKITEM_STATEMENT):
                if (get_tac_instructions_from_statement(instructions, c_body->arr[i]->s, var_map)) {
                    free(instructions->arr);
                    return 2;
                }

                break;

            case(BLOCKITEM_DECLARATION):
                // If declaration has no initializer we don't need to add any instructions
                if (c_body->arr[i]->d->init == NULL) break;

                // Else evaluate the initializer expressions
                TacVal rhs = emit_tac(instructions, c_body->arr[i]->d->init, var_map);
                TacVal lhs = {.type = TACVAL_VAR};
                strcpy(lhs.name, c_body->arr[i]->d->identfier);

                if (rhs.type == TACVAL_ERR) {
                    fprintf(stderr, "Error: TAC Emission failed while reading initializer\n");
                    
                    free(instructions->arr);
                    return 3;
                }

                if (TacInstructionArray_append(instructions, (TacInstruction) {.type = TACINSTRUCTION_COPY, .copy.dst = lhs, .copy.src = rhs})) {
                    free(instructions->arr);
                    return 4;
                }

                break;
        }
    }

    return 0;
}

// Get required instructions from statement
static int get_tac_instructions_from_statement(TacInstructionArray* instructions, Statement* c_statement, HashMap* var_map) {
    switch(c_statement->type) {
        case(STATEMENT_RETURN): { 
            TacVal return_val = emit_tac(instructions, c_statement->ret.value, var_map);

            if (return_val.type == TACVAL_ERR) {
                fprintf(stderr, "Error: TAC Emission failed\n");
                free(instructions->arr);
                return 2;
            }

            if (TacInstructionArray_append(instructions, (TacInstruction) {.type = TACINSTRUCTION_RETURN, .val = return_val})) {
                free(instructions->arr);
                return 3;
            }

            break;
        }

        case(STATEMENT_EXPRESSION): {
            // For an expression statement we just evaluate the expression without adding a return instruction
            if (emit_tac(instructions, c_statement->exp, var_map).type == TACVAL_ERR) {
                fprintf(stderr, "Error: TAC Emission failed\n");
                return 4;
            }

            break;
        }

        // Don't do anything for a null statement
        case(STATEMENT_NULL): break;
    }

    return 0;
}

static TacVal emit_and(TacInstructionArray* instructions, Expression* c_exp_1, Expression* c_exp_2, HashMap* var_map) {
    // Make false and end labels
    TacInstruction false_label = {.type = TACINSTRUCTION_LABEL};
    sprintf(false_label.label.identifier, "and_false.%d", and_label_count);

    TacInstruction end_label = {.type = TACINSTRUCTION_LABEL};
    sprintf(end_label.label.identifier, "and_end.%d", and_label_count);

    and_label_count++; // Keep increasing this for every 'and' condition

    // Generate instructions for first expression
    TacVal c_exp_1_val = emit_tac(instructions, c_exp_1, var_map);
    
    TacInstruction jump_if_zero_1 = {.type = TACINSTRUCTION_JUMPIFZERO, .conditional_jump.condition = c_exp_1_val};
    strncpy(jump_if_zero_1.conditional_jump.identifier, false_label.label.identifier, TOKEN_IDENTIFIER_LENGTH);
    if (TacInstructionArray_append(instructions, jump_if_zero_1)) {
        fprintf(stderr, "Error: Could not add instruction to TAC instruction array for conditional jump\n");
        return (TacVal) {.type = TACVAL_ERR};
    }
    
    // Generate instructions for second instructions
    TacVal c_exp_2_val = emit_tac(instructions, c_exp_2, var_map);
    
    TacInstruction jump_if_zero_2 = {.type = TACINSTRUCTION_JUMPIFZERO, .conditional_jump.condition = c_exp_2_val};
    strncpy(jump_if_zero_2.conditional_jump.identifier, false_label.label.identifier, TOKEN_IDENTIFIER_LENGTH);
    if (TacInstructionArray_append(instructions, jump_if_zero_2)) {
        fprintf(stderr, "Error: Could not add instruction to TAC instruction array for conditional jump\n");
        return (TacVal) {.type = TACVAL_ERR};
    }

    // Create result variable
    TacVal result = {.type = TACVAL_VAR};
    generate_temp_name(&result, var_map);

    TacInstruction copy_1 = {.type = TACINSTRUCTION_COPY, .copy.src = (TacVal) {.type = TACVAL_CONST, .val = 1}, .copy.dst = result};
    
    TacInstruction jump = {.type = TACINSTRUCTION_JUMP};
    strncpy(jump.unconditional_jump.identifier, end_label.label.identifier, TOKEN_IDENTIFIER_LENGTH);

    TacInstruction copy_0 = {.type = TACINSTRUCTION_COPY, .copy.src = (TacVal) {.type = TACVAL_CONST, .val = 0}, .copy.dst = result};

    if (TacInstructionArray_append(instructions, copy_1) ||
        TacInstructionArray_append(instructions, jump) ||
        TacInstructionArray_append(instructions, false_label) ||
        TacInstructionArray_append(instructions, copy_0) ||
        TacInstructionArray_append(instructions, end_label)) {
        fprintf(stderr, "Error: Could not add instruction to TAC instruction array\n");
        return (TacVal) {.type = TACVAL_ERR};
    }

    return result;
}

static TacVal emit_or(TacInstructionArray* instructions, Expression* c_exp_1, Expression* c_exp_2, HashMap* var_map) {
    // Make true and end labels
    TacInstruction true_label = {.type = TACINSTRUCTION_LABEL};
    sprintf(true_label.label.identifier, "or_true.%d", or_label_count);

    TacInstruction end_label = {.type = TACINSTRUCTION_LABEL};
    sprintf(end_label.label.identifier, "or_end.%d", or_label_count);

    or_label_count++; // Keep increasing this for every 'or' condition

    // Generate instructions for first expression
    TacVal c_exp_1_val = emit_tac(instructions, c_exp_1, var_map);
    
    TacInstruction jump_if_not_zero_1 = {.type = TACINSTRUCTION_JUMPIFNOTZERO, .conditional_jump.condition = c_exp_1_val};
    strncpy(jump_if_not_zero_1.conditional_jump.identifier, true_label.label.identifier, TOKEN_IDENTIFIER_LENGTH);
    if (TacInstructionArray_append(instructions, jump_if_not_zero_1)) {
        fprintf(stderr, "Error: Could not add instruction to TAC instruction array for conditional jump\n");
        return (TacVal) {.type = TACVAL_ERR};
    }
    
    // Generate instructions for second instructions
    TacVal c_exp_2_val = emit_tac(instructions, c_exp_2, var_map);
    
    TacInstruction jump_if_not_zero_2 = {.type = TACINSTRUCTION_JUMPIFNOTZERO, .conditional_jump.condition = c_exp_2_val};
    strncpy(jump_if_not_zero_2.conditional_jump.identifier, true_label.label.identifier, TOKEN_IDENTIFIER_LENGTH);
    if (TacInstructionArray_append(instructions, jump_if_not_zero_2)) {
        fprintf(stderr, "Error: Could not add instruction to TAC instruction array for conditional jump\n");
        return (TacVal) {.type = TACVAL_ERR};
    }

    // Create result variable
    TacVal result = {.type = TACVAL_VAR};
    generate_temp_name(&result, var_map);

    TacInstruction copy_1 = {.type = TACINSTRUCTION_COPY, .copy.src = (TacVal) {.type = TACVAL_CONST, .val = 1}, .copy.dst = result};
    
    TacInstruction jump = {.type = TACINSTRUCTION_JUMP};
    strncpy(jump.unconditional_jump.identifier, end_label.label.identifier, TOKEN_IDENTIFIER_LENGTH);

    TacInstruction copy_0 = {.type = TACINSTRUCTION_COPY, .copy.src = (TacVal) {.type = TACVAL_CONST, .val = 0}, .copy.dst = result};

    if (TacInstructionArray_append(instructions, copy_0) ||
        TacInstructionArray_append(instructions, jump) ||
        TacInstructionArray_append(instructions, true_label) ||
        TacInstructionArray_append(instructions, copy_1) ||
        TacInstructionArray_append(instructions, end_label)) {
        fprintf(stderr, "Error: Could not add instruction to TAC instruction array\n");
        return (TacVal) {.type = TACVAL_ERR};
    }

    return result;
}

static TacVal emit_tac(TacInstructionArray* instructions, Expression* c_exp, HashMap* var_map) {
    switch(c_exp->type) {
        // If expression is a constant or variable, no instruction
        case(EXP_CONST): {
            return (TacVal) {.type = TACVAL_CONST, .val = c_exp->constant};
        }
        case(EXP_VAR): {
            TacVal var_tacval = {.type = TACVAL_VAR};
            strcpy(var_tacval.name, c_exp->identifier);

            return var_tacval;
        }

        case(EXP_ASSIGNMENT): {
            TacVal result = emit_tac(instructions, c_exp->assignment->rvalue, var_map);
            TacVal var = emit_tac(instructions, c_exp->assignment->lvalue, var_map);

            if (result.type == TACVAL_ERR || var.type == TACVAL_ERR) {
                return (TacVal) {.type = TACVAL_ERR};
            }

            if (TacInstructionArray_append(instructions, (TacInstruction) {.type = TACINSTRUCTION_COPY, .copy.dst = var, .copy.src = result})) {
                fprintf(stderr, "Error: Could not add instruction to TAC instruction list for assignment operation\n");

                return (TacVal) {.type = TACVAL_ERR};
            }

            return var;
        }
        
        // If expression is a unary operation
        case(EXP_UNOP): {
            // Innermost first
            TacVal src = emit_tac(instructions, c_exp->unop->value, var_map);
            if (src.type == TACVAL_ERR) {
                return (TacVal) {.type = TACVAL_ERR};
            }

            // Destination variable (tmp.0, tmp.1 etc.)
            TacVal dst = {.type = TACVAL_VAR};
            generate_temp_name(&dst, var_map);

            // Add instruction
            TacInstruction instr = {.type = TACINSTRUCTION_UNARY, .unop.op = c_exp->unop->type, .unop.src = src, .unop.dst = dst};
            if (TacInstructionArray_append(instructions, instr)) {
                fprintf(stderr, "Error: Could not add instruction to TAC instruction array for unary operation\n");
                
                return (TacVal) {.type = TACVAL_ERR};
            }

            return dst;
        }

        // If expression is a binary operation
        case(EXP_BINOP): {
            // Since we have short-circuit evaluation for logical and, or
            if (c_exp->binop->type == BINOP_LOGAND) return emit_and(instructions, c_exp->binop->lhs, c_exp->binop->rhs, var_map);
            if (c_exp->binop->type == BINOP_LOGOR) return emit_or(instructions, c_exp->binop->lhs, c_exp->binop->rhs, var_map);

            // Two sources
            TacVal src1 = emit_tac(instructions, c_exp->binop->lhs, var_map);
            if (src1.type == TACVAL_ERR) {
                return (TacVal) {.type = TACVAL_ERR};
            }

            TacVal src2 = emit_tac(instructions, c_exp->binop->rhs, var_map);
            if (src2.type == TACVAL_ERR) {
                return (TacVal) {.type = TACVAL_ERR};
            }

            // Destination variable
            TacVal dst = {.type = TACVAL_VAR};
            generate_temp_name(&dst, var_map);

            // Add instruction
            TacInstruction instr = {.type = TACINSTRUCTION_BINARY, .binop.op = c_exp->binop->type, .binop.src1 = src1, .binop.src2 = src2, .binop.dst = dst};
            if (TacInstructionArray_append(instructions, instr)) {
                fprintf(stderr, "Error: Could not add instruction to TAC instruction array for binary operation\n");
                
                return (TacVal) {.type = TACVAL_ERR};
            }

            return dst;
        }
    }

    return (TacVal) {.type = TACVAL_ERR};
}

// If a TAC function has no return instruction this function adds an additional Return(0) instruction at the end
static int fix_no_return(TacInstructionArray* instructions) {
    int has_return = 0;

    for (int i = 0; i < instructions->size; i++) {
        if (instructions->arr[i].type == TACINSTRUCTION_RETURN) {
            has_return = 1;
            break;
        }
    }

    if (!has_return) {
        TacVal return_val = {.type = TACVAL_CONST, .val = 0};

        if (TacInstructionArray_append(instructions, (TacInstruction) {.type = TACINSTRUCTION_RETURN, .val = return_val})) {
            fprintf(stderr, "Error: Could not add return instruction to end of non-void function\n");
            
            return 1;
        }
    }

    return 0;
}

static void pretty_print_tac_val(TacVal val) {
    switch(val.type) {
        case(TACVAL_CONST): printf("%d", val.val); break;
        case(TACVAL_VAR): printf("%s", val.name); break;
        case(TACVAL_ERR): printf("ERR"); break;
    }
}

static void pretty_print_tac_instructions(TacInstructionArray instructions) {
    for (int i = 0; i < instructions.size; i++) {
        switch(instructions.arr[i].type) {
            case(TACINSTRUCTION_UNARY):
                pretty_print_tac_val(instructions.arr[i].unop.dst);
                
                printf("=");
                
                switch(instructions.arr[i].unop.op) {
                    case(UNOP_COMPLEMENT): printf("Complement("); break;
                    case(UNOP_NEGATE): printf("Negate("); break;
                    case(UNOP_LOGNOT): printf("LogNot("); break;
                }
                
                pretty_print_tac_val(instructions.arr[i].unop.src);
                printf(");");

                break;
            
            case(TACINSTRUCTION_BINARY):
                pretty_print_tac_val(instructions.arr[i].binop.dst);
                
                printf("=");
                
                switch(instructions.arr[i].binop.op) {
                    case(BINOP_ADD): printf("Add("); break;
                    case(BINOP_SUB): printf("Subtract("); break;
                    case(BINOP_MUL): printf("Multiply("); break;
                    case(BINOP_DIV): printf("Divide("); break;
                    case(BINOP_MOD): printf("Modulus("); break;
                    case(BINOP_AND): printf("And("); break;
                    case(BINOP_OR): printf("Or("); break;
                    case(BINOP_XOR): printf("Xor("); break;
                    case(BINOP_LSHIFT): printf("LShift("); break;
                    case(BINOP_RSHIFT): printf("RShift("); break;
                    case(BINOP_LOGAND): printf("LogAnd("); break;
                    case(BINOP_LOGOR): printf("LogOr("); break;
                    case(BINOP_EQUAL): printf("Equal("); break;
                    case(BINOP_NOTEQUAL): printf("NotEqual("); break;
                    case(BINOP_LESSTHAN): printf("LessThan("); break;
                    case(BINOP_GREATERTHAN): printf("GreaterThan("); break;
                    case(BINOP_LESSTHANOREQUAL): printf("LessThanOrEqual("); break;
                    case(BINOP_GREATERTHANOREQUAL): printf("GreaterThanOrEqual("); break;
                }
                
                pretty_print_tac_val(instructions.arr[i].binop.src1);
                printf(",");
                pretty_print_tac_val(instructions.arr[i].binop.src2);

                printf(");");

                break;
            
            case(TACINSTRUCTION_RETURN):
                printf("Return ");

                pretty_print_tac_val(instructions.arr[i].val);

                printf(";");

                break;

            case(TACINSTRUCTION_COPY):
                printf("Copy(");

                pretty_print_tac_val(instructions.arr[i].copy.src);
                printf(",");
                pretty_print_tac_val(instructions.arr[i].copy.dst);

                printf(");");

                break;
            
            case(TACINSTRUCTION_JUMP):
                printf("Jump('%s');", instructions.arr[i].unconditional_jump.identifier);
                break;

            case(TACINSTRUCTION_JUMPIFZERO):
                printf("JumpIfZero(");

                pretty_print_tac_val(instructions.arr[i].conditional_jump.condition);
                printf(",");
                printf("'%s'", instructions.arr[i].conditional_jump.identifier);

                printf(");");

                break;

            case(TACINSTRUCTION_JUMPIFNOTZERO):
                printf("JumpIfNotZero(");

                pretty_print_tac_val(instructions.arr[i].conditional_jump.condition);
                printf(",");
                printf("'%s'", instructions.arr[i].conditional_jump.identifier);

                printf(");");

                break;

            case(TACINSTRUCTION_LABEL):
                printf("Label('%s');", instructions.arr[i].label.identifier);

                break;
        }

        printf("\n");
    }
}

void pretty_print_tac(TacProgram* program) {
    printf("Program(\n");
    printf("Function(\n");
    printf("name='%s'\n", program->function->name);
    printf("body=(\n"); pretty_print_tac_instructions(program->function->instructions); 
    printf(")\n");
    printf(")\n");
    printf(")\n");
}