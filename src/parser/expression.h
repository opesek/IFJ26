/**
 * 
 * File: expression.h
 * Author: Július Kundrát
 * Reviewer: Matyáš Vrňák
 * Date: 06.10.26
 * 
 * Description: 
 * 
 */

#ifndef EXPRESSION_H_
#define EXPRESSION_H_

#include "ast.h"

/// @brief Parses an expression
/// @return Pointer to the AST node representing the parsed expression
AstNode* parse_expression(Token* cur_token);


#endif