/**
 * 
 * File: semantic.c
 * Author: Július Kundrát
 * Reviewer: Ondřej Pešek
 * Date: 06.10.26
 * 
 * Description: 
 * 
 */

#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "parser.h"
#include <stdlib.h>

typedef enum { SYM_VAR, SYM_FUNC } SymbolType;

typedef struct {

    SymbolType kind;
    char* key;
    DataType_t data_type;
    bool is_mutable;
    bool type_known;
    
    size_t param_count;
    DataType_t *param_types;
    AstNode_t *func_ast_node;
    
    char *codegen_name;
    
} SymbolData;

typedef struct SymTable_t SymTable;

//-----SymTable functions-----


/// @brief Initializes a new symbol table
/// @return Pointer to the initialized symbol table
SymTable* symtable_init(void);

/// @brief Inserts a new symbol into the symbol table
/// @param table Pointer to the symbol table
/// @param key The key of the symbol
/// @param data The data associated with the symbol
/// @return true = symbol was inserted successfully, false = key already exists
bool symtable_insert(SymTable *table, const char *key, SymbolData data);

/// @brief Searches for a symbol in the symbol table
/// @param table Pointer to the symbol table
/// @param key The key of the symbol to search for
/// @return Pointer to the SymbolData if found, NULL if not found
SymbolData *symtable_search(SymTable *table, const char *key);

/// @brief Frees the memory allocated for the symbol table
/// @param table Pointer to the symbol table to free
void symtable_free(SymTable *table);

typedef struct ScopeStack_t ScopeStack;

///-----ScopeStack functions-----

/// @brief Initializes a new scope stack
/// @return Pointer to the initialized scope stack
ScopeStack* scopestack_init(void);


/// @brief Pushes a new scope onto the stack
/// @param stack Pointer to the scope stack
void scopestack_push(ScopeStack *stack);

/// @brief Pops the top scope from the stack
/// @param stack Pointer to the scope stack
void scopestack_pop(ScopeStack *stack);

/// @brief Inserts a new symbol into the current scope of the stack
/// @param stack Pointer to the scope stack
/// @param key The key of the symbol
/// @param data The data associated with the symbol
/// @return true = symbol was inserted successfully, false = key already exists in the current scope
bool scopestack_insert_current(ScopeStack *stack, const char *key, SymbolData data);

/// @brief Searches for a symbol in the scope stack
/// @param stack Pointer to the scope stack
/// @param key The key of the symbol to search for
/// @return Pointer to the SymbolData if found, NULL if not found
SymbolData *scopestack_lookup(ScopeStack *stack, const char *key);

#endif