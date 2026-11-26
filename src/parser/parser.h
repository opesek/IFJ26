/**
 * 
 * Soubor: parser.h
 * Autor: Matyáš Vrňák
 * Revizori: Adam Frýdek, Ondřej Pešek, Július Kundrát
 * Datum: 06.10.26
 * 
 * Popis: Rozhraní syntaktického analyzátoru. Deklaruje funkci parse_program(), která provede
 * syntaktickou analýzu celého programu a vrátí kořen sestaveného AST.
 * 
 */

#ifndef PARSER_H
#define PARSER_H

#include "ast.h"

/// @brief Parsuje vstup programu a vrati AST reprezentaci
/// @return Pointer na koren AST (AST_PROGRAM)
AstNode_t* parse_program(void);

/// @brief Funkce pro expression na parsovani functino callu
/// @param token aktualni token pointer ze ktereho se ma pokracovat a ve kterem je nacteny aktualni T_ID
/// @return Ukazatel na alokovanout AST nodu funkce
AstNode_t *parse_function_call_wrap(Token_t *token);

/// @brief Funkce pro expression na zjisteni zda aktualni symbol a nasledujici je function call
/// @param token aktualni token pointer ze ktereho se ma pokracovat a ve kterem je nacteny aktualni T_ID
/// @return Bool jestli to je function call nebo ne
bool is_function_call(Token_t *token);

#endif