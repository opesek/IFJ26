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

int get_token(Token_t *token);

int peek_token(Token_t *token);

#endif