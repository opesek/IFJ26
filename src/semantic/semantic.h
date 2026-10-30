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

void semantic_analyze(AstNode *program_root, SymTable *global_func_table);

#endif