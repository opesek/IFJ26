/**
 *
 * Súbor: ast.h
 * Autor: Julius Kundrat
 * Recenzent: Matyas Vrnak, Adam Frýdek, Ondřej Pešek
 * Dátum: 19.10.26
 *
 * Popis: Definuje štruktúru AST (AstNode_t s úniou dát podľa druhu uzla), zoznam uzlov,
 * dátové typy, vstavané funkcie a funkcie na vytváranie uzlov a zoznamov.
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
    BUILTIN_NONE, // používateľská funkcia
    BUILTIN_PRINT, BUILTIN_READLINE, BUILTIN_READINT, BUILTIN_READDOUBLE,
    BUILTIN_TOSTR, BUILTIN_TOINT, BUILTIN_STRLENGTH, BUILTIN_SUBSTR,
    BUILTIN_ORD, BUILTIN_CHR, BUILTIN_READBOOLEAN, BUILTIN_FLOOR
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
            AstNode_t *init_expr;
        } decl;

        // AST_ASSIGN
        struct {
            char *name;
            char *cg_name;
            AstNode_t *value_expr;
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
            bool is_member;
        } func_call;

        // AST_BIN_OP / AST_UN_OP
        struct {
            TokenType_t op;
            AstNode_t *left;           // NULL pre unárny operátor
            AstNode_t *right;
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

        // Literály
        struct {
            int int_val;  // TODO ďalšie dátové typy
            double double_val;
            char *str_val;
        } literal;

    } data;
};

///-----Funkcie pre AST-----

/// @brief Vytvorí nový uzol AST so zadaným druhom a pozíciou
/// @param kind Druh uzla AST
/// @param pos_x Pozícia kurzora na osi x
/// @param pos_y Pozícia kurzora na osi y
/// @return Ukazovateľ na novovytvorený uzol AST
AstNode_t* ast_new_node(AstNodeKind_t kind, int pos_x, int pos_y);

/// @brief Vytvorí nový prázdny zoznam uzlov AST
/// @return Ukazovateľ na novovytvorený zoznam uzlov AST
AstNodeList_t* ast_new_list();

/// @brief Pridá uzol AST buď do ešte neobsadeného prvku, alebo pripojí nový prvok na koniec AstNodeList_t; ak je zoznam NULL, vytvorí na začiatku nový zoznam
/// @param list Ukazovateľ na ukazovateľ na zoznam uzlov AST
/// @param node Ukazovateľ na uzol AST, ktorý sa má pridať
void ast_list_append(AstNodeList_t** list, AstNode_t* node);

#endif