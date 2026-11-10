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

#ifndef IFJ26_SEMANTIC_H
#define IFJ26_SEMANTIC_H

#include "parser.h"
#include "symtable.h"

void semantic_analyze(AstNode_t *program_root);

#endif