/**
 * 
 * File: ast.h
 * Author: Julius Kundrat
 * Reviewer: Matyas Vrnak, Adam Frýdek, Ondřej Pešek
 * Date: 19.10.26
 * 
 * Description: Definuje strukturu AST (AstNode_t s unionem dat podle druhu uzlu), seznam uzlů,
 * datové typy, vestavěné funkce a funkce pro vytváření uzlů a seznamů.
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
    AST_PROGRAM, AST_IMPORT, AST_FUNCTION, AST_BLOCK,
    AST_PARAM,
    AST_DECL, AST_ASSIGN, AST_IF, AST_WHILE, AST_RETURN,
    AST_FUNC_CALL,
    AST_BIN_OP, AST_UN_OP, AST_INT2FLOAT, AST_VAR_REF,
    AST_LIT_INT, AST_LIT_DOUBLE, AST_LIT_STRING, AST_LIT_UNIT, AST_LIT_BOOL
} AstNodeKind_t;

typedef enum {
    BUILTIN_NONE, // user function
    BUILTIN_PRINT, BUILTIN_READLINE, BUILTIN_READINT, BUILTIN_READDOUBLE,
    BUILTIN_TOSTR, BUILTIN_TOINT, BUILTIN_STRLENGTH, BUILTIN_SUBSTR,
    BUILTIN_ORD, BUILTIN_CHR, BUILTIN_READBOOLEAN
} Builtin_t;


typedef struct AstNode AstNode_t;

typedef struct AstNodeList {
    AstNode_t* node;
    struct AstNodeList* next;
} AstNodeList_t;

struct AstNode {
    AstNodeKind_t kind;
    int x, y;
    DataType_t type;

    union {
        // AST_PROGRAM
        struct { 
            AstNodeList_t *funcs;
            AstNodeList_t *imports;
        } program;

        // AST_IMPORT
        struct{
            char *name;
        } import;

        // AST_BLOCK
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

        // AST_PARAM
        struct {
            char *name;
            DataType_t param_type;
            char *cg_name;
        } param;

        // AST_DECL
        struct {
            char *name;
            char *cg_name;
            bool is_mutable;          // true = var, false = val
            DataType_t decl_type;
            AstNode_t *init_expr;       // Expression or AST_FUNC_CALL
        } decl;

        // AST_ASSIGN
        struct {
            char *name;
            char *cg_name;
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
            Builtin_t builtin_type;
        } func_call;

        // AST_BIN_OP / AST_UN_OP
        struct {
            TokenType_t op;
            AstNode_t *left;
            AstNode_t *right;           // NULL for unary operator
        } expr;

        // AST_INT2FLOAT
        struct { 
            AstNode_t *operand;
        } conv;

        // AST_VAR_REF
        struct {
            char* name;
            char* cg_name;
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
/// @param pos_x The position of cursor on x axis
/// @param pos_y The position of cursor on y axis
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