/**
 * 
 * File: expression.h
 * Author: Július Kundrát
 * Reviewer: Matyáš Vrňák
 * Date: 06.10.26
 * 
 * Description: Interface of the expression parser. Declares parse_expression(), which is called by the parser
 * to parse an expression using precedence analysis and return it as an AST subtree.
 * 
 */

#ifndef EXPRESSION_H_
#define EXPRESSION_H_

#include "token.h"
#include "ast.h"

/// @brief Parses an expression
/// @return Pointer to the AST node representing the parsed expression
AstNode_t* parse_expression(Token_t* cur_token);


#endif