/**
 * 
 * File: ast.h
 * Author: Julius Kundrat
 * Reviewer: Matyas Vrnak, Adam Frýdek, Ondřej Pešek, Július Kundrát
 * Date: 19.10.26
 * 
 * Description: 
 * 
 */

#ifndef AST_H
#define AST_H

#include <stdbool.h>
#include "token.h"

typedef enum {
    DT_UNKNOWN,
    DT_INT,
    DT_DOUBLE,
    DT_STRING,
    DT_UNIT,
    DT_BOOL,
    DT_ANY
} DataType_t;

typedef enum {
    OP_ADD, OP_SUB, 
    OP_MUL, OP_DIV,
    OP_LT, OP_GT, OP_LE, OP_GE,
    OP_EQ, OP_NEQ, 
} OpType_t;

typedef enum {
    AST_PROGRAM,
    AST_IMPORT,
    AST_FUNCTION,
    AST_BLOCK,
    AST_DECL,
    AST_ASSIGN,
    AST_IF,
    AST_WHILE,
    AST_RETURN,
    AST_FUNC_CALL,
    AST_BIN_OP,
    AST_UN_OP,
    AST_VAR_REF,
    AST_LIT_INT, AST_LIT_DOUBLE, AST_LIT_STRING, AST_LIT_UNIT, AST_LIT_BOOL
} AstNodeKind_t;

/*

*/

typedef struct AstNode AstNode_t;

typedef struct AstNodeList {
    AstNode_t* node;
    struct AstNodeList* next;
} AstNodeList_t;

struct AstNode {
    AstNodeKind_t kind;
    int x, y;

    union {
        struct { 
            AstNodeList_t *funcs;
            AstNodeList_t *imports;
        } program;

        struct{
            char *name;
        } import;

        struct { 
            AstNodeList_t *statements;
        } block;

        // AST_FUNC
        struct {
            char* name;
            bool is_main;
            AstNodeList_t* params;
            DataType_t ret_type;
            AstNode_t* body_block;
        } function;

        // AST_DECL
        struct {
            char *name;
            bool is_mutable;          // true = var, false = val
            DataType_t declared_type;   // TYPE_UNKNOWN if ': Typ' missing
            AstNode_t *init_expr;       // Expression or AST_FUNC_CALL
        } decl;

        // AST_ASSIGN
        struct {
            char *name;
            AstNode_t *value_expr;      // Expression or AST_FUNC_CALL
        } assign;

        // AST_IF
        struct {
            AstNode_t *condition;
            AstNode_t *then_block;
            AstNode_t *else_block;
        } if_stmt;

        // AST_WHILE
        struct {
            AstNode_t *condition;
            AstNode_t *body_block;
        } while_stmt;

        // AST_RETURN
        struct { 
            AstNode_t *expr; 
        } ret_stmt;

        // AST_FUNC_CALL
        struct {
            char *func_name;
            AstNodeList_t *args;
        } func_call;

        // AST_BIN_OP / AST_UN_OP
        struct {
            TokenType_t op;
            AstNode_t *left;
            AstNode_t *right;           // NULL for unary operator
        } expr;

        // AST_VAR_REF
        struct {
            char *name;
        } var_reference;

        // Literals
        struct {
            int int_val;  // TODO other datatypes
            double double_val;
            char *str_val;
        } literal;

    } data;
};

///-----AST functions-----

/// @brief Creates a new AST node with the specified kind and line number
/// @param kind The kind of the AST node
/// @param line The line number where the node is located
/// @return Pointer to the newly created AST node
AstNode_t* ast_new_node(AstNodeKind_t kind, int pos_x, int pos_y);

/// @brief Creates a new empty AST node list 
/// @return Pointer to the newly created AST node list
AstNodeList_t* ast_new_list();

/// @brief Appends an AST node to either unpopulated node or links a new list to the end of AstNodeList_t, also check if its NULL and makes a new list at the beginning
/// @param list Pointer to the pointer of the AST node list
/// @param node Pointer to the AST node to be appended
void ast_list_append(AstNodeList_t** list, AstNode_t* node);

#endif