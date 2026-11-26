/**
 * 
 * File: codegen.h
 * Author: Julius Kundrat
 * Reviewer: Matyas Vrnak, Adam Frydek, Ondra Pesek
 * Date: 06.10.26
 * 
 * Description: Declares generate_code function, which seves as the entry point of generating code from AST
 * 
 */

#ifndef CODEGEN_H
#define CODEGEN_H

#include "ast.h"

/// @brief Generates IFJCode26 code from AST
/// @param root root node of the AST
void generate_code(AstNode_t* root);

#endif