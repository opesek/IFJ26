/**
 * 
 * File: semantic.h
 * Author: Ondřej Pešek
 * Reviewer: Július Kundrát
 * Date: 06.10.26
 * 
 * Description: 
 * 
 */

#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "ast.h"

void semantic_analyze(AstNode_t *program_root);

#endif