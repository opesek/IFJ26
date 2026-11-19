/**
 * 
 * File: lexer.h
 * Author: Adam Frýdek
 * Reviewer: Matyáš Vrňák
 * Date: 12.10.26
 * 
 * Description: 
 * 
 */

#ifndef LEXER_H
#define LEXER_H

#include "token.h"

// Bud otevre soubor s fname a vrati nulu nebo jednicku kdyz nebyl nalezen soubor
// Pokud je fname == NULL, cte z stdin
int lexer_init(char *fname);

// Bere ukazatel na inicializovanou strukturu a vraci ji naplnenou
void get_token(Token_t *token);

// Bere ukazatel na inicializovanou strukturu a vraci ji naplnenou
void peek_token(Token_t *token);

#endif