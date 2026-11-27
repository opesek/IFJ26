/**
 * 
 * Soubor: symtable.h
 * Autor: Július Kundrát
 * Revizor: Ondřej Pešek
 * Datum: 06.10.26
 * 
 * Popis: Tento program deklaruje strukturu SymbolData a všechny funkce API ScopeStack. Tyto funkce volá "semantic.c"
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


///-----Funkce ScopeStack-----

/// @brief Inicializuje nový zásobník rozsahů
/// @return Ukazatel na inicializovaný zásobník rozsahů
ScopeStack_t* scopestack_init(void);

/// @brief Vloží nový rozsah na zásobník
/// @param stack Ukazatel na zásobník rozsahů
void scopestack_push(ScopeStack_t* stack);

/// @brief Odebere vrchní rozsah ze zásobníku
/// @param stack Ukazatel na zásobník rozsahů
void scopestack_pop(ScopeStack_t* stack);

/// @brief Vloží nový symbol do aktuálního rozsahu zásobníku
/// @param stack Ukazatel na zásobník rozsahů
/// @param data Data přiřazená k symbolu
/// @return true = symbol byl úspěšně vložen, false = klíč již v aktuálním rozsahu existuje
bool scopestack_insert(ScopeStack_t* stack, SymbolData_t* data);

/// @brief Vyhledá symbol v zásobníku rozsahů
/// @param stack Ukazatel na zásobník rozsahů
/// @param key Klíč hledaného symbolu
/// @return Ukazatel na SymbolData pokud byl nalezen, NULL pokud nebyl nalezen
SymbolData_t* scopestack_lookup(ScopeStack_t* stack, const char* key);

/// @brief Vyhledá symbol v aktuálním rozsahu
/// @param stack Ukazatel na zásobník rozsahů
/// @param key Klíč hledaného symbolu
/// @return Ukazatel na SymbolData pokud byl nalezen, NULL pokud nebyl nalezen
SymbolData_t* scopestack_lookup_current(ScopeStack_t* stack, const char* key);

/// @brief Uvolní celý zásobník rozsahů
/// @param stack Ukazatel na zásobník rozsahů
void scopestack_free(ScopeStack_t* stack);

#endif