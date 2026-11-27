/**
 *
 * Súbor: codegen.h
 * Autor: Július Kundrát
 * Recenzenti: Matyáš Vrňák, Adam Frýdek, Ondra Pešek
 * Dátum: 06.10.26
 *
 * Popis: Deklaruje funkciu generate_code, ktorá slúži ako vstupný bod
 * generovania kódu z AST
 *
 */

#ifndef CODEGEN_H
#define CODEGEN_H

#include "ast.h"

/// @brief Vygeneruje kód IFJcode26 z AST
/// @param root Koreňový uzol AST
void generate_code(AstNode_t *root);

#endif