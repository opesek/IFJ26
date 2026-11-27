/**
 *
 * Súbor: expression.h
 * Autor: Július Kundrát
 * Recenzent: Matyáš Vrňák
 * Dátum: 06.10.26
 *
 * Popis: Rozhranie parsera výrazov. Deklaruje parse_expression(), ktorú volá
 * parser na spracovanie výrazu pomocou precedenčnej analýzy a vráti ho ako
 * podstrom AST.
 *
 */

#ifndef EXPRESSION_H_
#define EXPRESSION_H_

#include "token.h"
#include "ast.h"

/// @brief Spracuje výraz
/// @param cur_token Ukazovateľ na aktuálny token
/// @return Ukazovateľ na uzol AST reprezentujúci spracovaný výraz
AstNode_t *parse_expression(Token_t *cur_token);

#endif