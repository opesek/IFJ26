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
} DataType;

typedef enum {
    OP_ADD, OP_SUB, 
    OP_MUL, OP_DIV,
    OP_LT, OP_GT, OP_LE, OP_GE,
    OP_EQ, OP_NEQ, 
} OpType;

typedef enum {
    AST_PROGRAM,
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
    AST_LIT_INT, AST_LIT_DOUBLE, AST_LIT_STRING, AST_LIT_UNIT
} AstNodeKind;

typedef struct AstNode_t AstNode;

typedef struct AstNodeList_t {
    AstNode* node;
    struct AstNodeList_t* next;
} AstNodeList;

struct AstNode {
    AstNodeKind kind;
    int line;

    union {
        struct { 
            AstNodeList *funcs;
            AstNodeList *decls;
        } program;

        // AST_FUNC
        struct {
            char* name;
            AstNodeList* params;
            DataType ret_type;
            AstNode* body;
        } function;

        // AST_DECL
        struct {
            char *name;
            bool is_mutable;          // true = var, false = val
            DataType declared_type;   // TYPE_UNKNOWN if ': Typ' missing
            AstNode *init_expr;       // Expression or AST_FUNC_CALL
        } decl;

        // AST_ASSIGN
        struct {
            char *name;
            AstNode *value_expr;      // Expression or AST_FUNC_CALL
        } assign;

        // AST_IF
        struct {
            AstNode *condition;
            AstNode *then_block;
            AstNode *else_block;
        } if_stmt;

        // AST_WHILE
        struct {
            AstNode *condition;
            AstNode *body_block;
        } while_stmt;

        // AST_RETURN
        struct { 
            AstNode *expr; 
        } ret_stmt;

        // AST_FUNC_CALL
        struct {
            char *func_name;
            AstNodeList *args;
        } func_call;

        // AST_BIN_OP / AST_UN_OP
        struct {
            TokenType op;
            AstNode *left;
            AstNode *right;           // NULL for unary operator
        } expr;

        // AST_VAR_REF
        struct {
            char *name;
        } var_reference;

        // Literals
        struct {
            int int_val;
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
AstNode* ast_new_node(AstNodeKind kind, int pos_y);

/// @brief Appends an AST node to the end of an AST node list
/// @param list Pointer to the pointer of the AST node list
/// @param node Pointer to the AST node to be appended
void ast_list_append(AstNodeList** list, AstNode* node);

#endif