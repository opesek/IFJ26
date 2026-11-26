/**
 * 
 * File: parser.h
 * Author: Matyáš Vrňák
 * Reviewer: Adam Frýdek, Ondřej Pešek, Július Kundrát
 * Date: 06.10.26
 * 
 * Description: Rozhraní syntaktického analyzátoru. Deklaruje funkci parse_program(), která provede
 * syntaktickou analýzu celého programu a vrátí kořen sestaveného AST.
 * 
 */

#ifndef PARSER_H
#define PARSER_H

#include "ast.h"

/// @brief Parses the input program and returns the AST representation
/// @return Pointer to the root of the AST (AST_PROGRAM)
AstNode_t* parse_program(void);

#endif