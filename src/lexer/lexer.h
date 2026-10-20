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

int get_token(TokenType *token, int cur_x, int cur_y);
 
 /*
 
    Zde bude verejna funkce na get_token co si budou volat jine funkce
 
 */

#endif