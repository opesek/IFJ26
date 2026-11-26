/**
 * 
 * File: lexer.h
 * Author: Adam Frýdek
 * Reviewer: Matyáš Vrňák
 * Date: 12.10.26
 * 
 * Description: Rozhraní lexikálního analyzátoru. Deklaruje funkce pro inicializaci lexeru
 * a získávání tokenů.
 * 
 */

#ifndef LEXER_H
#define LEXER_H

#include "token.h"

/// @brief Loads the whole source code to the memory
/// @param fname Path to the source file, or NULL to read from stdin
/// @return 0 on success, 1 on 'file not found'
int lexer_init(char *fname);


/// @brief Reads next token and moves the lexer forward
/// @param token Pointer to token struct that will be filled
void get_token(Token_t *token);


/// @brief Reads next token but lexer doesn't move
/// @param token Pointer to token struct that will be filled
void peek_token(Token_t *token);

#endif