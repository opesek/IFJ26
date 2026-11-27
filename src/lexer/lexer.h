/**
 * 
 * Soubor: lexer.h
 * Autor: Adam Frýdek
 * Revizor: Matyáš Vrňák
 * Datum: 12.10.26
 * 
 * Popis: Rozhraní lexikálního analyzátoru. Deklaruje funkce pro inicializaci lexeru
 * a získávání tokenů.
 * 
 */

#ifndef LEXER_H
#define LEXER_H

#include "token.h"

/// @brief Načte celý zdrojový kód do paměti
/// @param fname Cesta ke zdrojovému souboru, nebo NULL pro čtení ze stdin
/// @return 0 při úspěchu, 1 při chybě 'soubor nenalezen'
int lexer_init(char *fname);


/// @brief Přečte další token a posune lexer vpřed
/// @param token Ukazatel na strukturu tokenu, která bude vyplněna
void get_token(Token_t *token);


/// @brief Přečte další token, ale lexer se neposune
/// @param token Ukazatel na strukturu tokenu, která bude vyplněna
void peek_token(Token_t *token);

#endif