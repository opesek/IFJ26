/**
 * 
 * File: symtable.h
 * Author: Július Kundrát
 * Reviewer: Ondřej Pešek
 * Date: 06.10.26
 * 
 * Description: This program declares SymbolData struct and all ScopeStack API functions. These functions are called by "semantic.c"
 * 
 */

#ifndef SYMTABLE_H
#define SYMTABLE_H

#include <stdlib.h>
#include <stdbool.h>
#include "ast.h"

typedef enum { SYM_VAR, SYM_FUNC } SymbolType_t;

typedef struct SymbolData {

    char* key;
    SymbolType_t kind;
    DataType_t data_type;
    char* codegen_name;

    union{
        struct {
            bool is_mutable;
            bool is_init;
        } var;

        struct {
            bool is_defined;
            size_t param_count;
            DataType_t* param_types;
            AstNode_t* func_ast_node;
        } func;
    } as;

} SymbolData_t;

typedef struct ScopeStack ScopeStack_t;


///-----ScopeStack functions-----

/// @brief Initializes a new scope stack
/// @return Pointer to the initialized scope stack
ScopeStack_t* scopestack_init(void);

/// @brief Pushes a new scope onto the stack
/// @param stack Pointer to the scope stack
void scopestack_push(ScopeStack_t* stack);

/// @brief Pops the top scope from the stack
/// @param stack Pointer to the scope stack
void scopestack_pop(ScopeStack_t* stack);

/// @brief Inserts a new symbol into the current scope of the stack
/// @param stack Pointer to the scope stack
/// @param data The data associated with the symbol
/// @return true = symbol was inserted successfully, false = key already exists in the current scope
bool scopestack_insert(ScopeStack_t* stack, SymbolData_t* data);

/// @brief Searches for a symbol in the scope stack
/// @param stack Pointer to the scope stack
/// @param key The key of the symbol to search for
/// @return Pointer to the SymbolData if found, NULL if not found
SymbolData_t* scopestack_lookup(ScopeStack_t* stack, const char* key);

/// @brief Searches for a symbol in the current scope
/// @param stack Pointer to the scope stack
/// @param key The key of the symbol to search for
/// @return Pointer to the SymbolData if found, NULL if not found
SymbolData_t* scopestack_lookup_current(ScopeStack_t* stack, const char* key);

/// @brief Frees the whole scope stack
/// @param stack Pointer to the scope stack
void scopestack_free(ScopeStack_t* stack);

#endif