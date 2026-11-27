/**
 *
 * Soubor: parser.h
 * Autor: Matyáš Vrňák
 * Revizoři: Adam Frýdek, Ondřej Pešek, Július Kundrát
 * Datum: 06.10.26
 *
 * Popis: Rozhraní syntaktického analyzátoru. Deklaruje funkci parse_program(),
 * která provede syntaktickou analýzu celého programu a vrátí kořen sestaveného
 * AST.
 *
 */

#ifndef PARSER_H
#define PARSER_H

#include "ast.h"

/// @brief Parsuje vstup programu a vrátí AST reprezentaci
/// @return Ukazatel na kořen AST (AST_PROGRAM)
AstNode_t *parse_program(void);

/// @brief Funkce pro výraz na parsování volání funkce
/// @param token aktuální ukazatel na token ze kterého se má pokračovat a ve
/// kterém je načtený aktuální T_ID
/// @return Ukazatel na alokovaný AST uzel funkce
AstNode_t *parse_function_call_wrap(Token_t *token);

/// @brief Funkce pro výraz na zjištění zda aktuální symbol a následující je
/// volání funkce
/// @param token aktuální ukazatel na token ze kterého se má pokračovat a ve
/// kterém je načtený aktuální T_ID
/// @return Bool jestli to je volání funkce nebo ne
bool is_function_call(Token_t *token);

#endif