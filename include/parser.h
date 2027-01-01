#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"
#include "da.h"

#include <stdio.h>
#include <stdlib.h>

// Data structures for C AST
typedef struct Expression Expression;
typedef struct Unop Unop;
typedef struct Binop Binop;
typedef struct Assignment Assignment;
typedef struct Conditional Conditional;
typedef struct Statement Statement;

typedef enum {
    EXP_CONST,
    EXP_VAR,
    EXP_UNOP,
    EXP_BINOP,
    EXP_ASSIGNMENT,
    EXP_CONDITIONAL
} ExpressionType;

struct Expression {
    ExpressionType type;
    
    union {
        int constant;
        char identifier[TOKEN_IDENTIFIER_LENGTH];
        Unop* unop;
        Binop* binop;
        Assignment* assignment;
        Conditional* conditional;
    };
};

struct Assignment {
    Expression* lvalue;
    Expression* rvalue;
};

struct Conditional {
    Expression* condition;
    Expression* then;
    Expression* else_exp;
};

typedef enum {
    UNOP_COMPLEMENT,
    UNOP_NEGATE,
    UNOP_LOGNOT
} UnopType;

struct Unop {
    UnopType type;
    Expression* value;
};

typedef enum {
    BINOP_ADD,
    BINOP_SUB,
    BINOP_MUL,
    BINOP_DIV,
    BINOP_MOD,

    BINOP_OR,
    BINOP_AND,
    BINOP_XOR,
    BINOP_LSHIFT,
    BINOP_RSHIFT,

    BINOP_LOGAND,
    BINOP_LOGOR,
    BINOP_EQUAL,
    BINOP_NOTEQUAL,
    BINOP_LESSTHAN,
    BINOP_GREATERTHAN,
    BINOP_LESSTHANOREQUAL,
    BINOP_GREATERTHANOREQUAL
} BinopType;

struct Binop {
    BinopType type;
    Expression* lhs;
    Expression* rhs;
};

typedef enum {
    STATEMENT_RETURN,
    STATEMENT_EXPRESSION,
    STATEMENT_IF,
    STATEMENT_NULL
} StatementType;

struct Statement {
    StatementType type;

    union {
        struct {
            Expression* value;
        } ret;

        Expression* exp;

        struct {
            Expression* condition;
            Statement* then;
            Statement* else_statement;
        } if_statement;
    };
};

typedef struct {
    char identifier[TOKEN_IDENTIFIER_LENGTH];
    Expression* init; // Optional
} Declaration;

typedef enum {
    BLOCKITEM_STATEMENT,
    BLOCKITEM_DECLARATION
} BlockItemType;

typedef struct {
    BlockItemType type;

    union {
        Statement* s;
        Declaration* d;
    }; 
} BlockItem;

DA_DEFINE(BlockItem*, BlockItemArray)

typedef struct {
    char name[TOKEN_IDENTIFIER_LENGTH];
    BlockItemArray body;
} Function;

typedef struct {
    Function* function;
} Program;

Program* get_ast(Lexer* lexer);
void pretty_print(Program* program);
void free_ast(Program* program);

void free_block_body(BlockItemArray* body);
void free_block_item(BlockItem* item);
void free_statement(Statement* statement);
void free_declaration(Declaration* declaration);
void free_expression(Expression* exp);

#endif