/**
 * 
 * File: symtable.c
 * Author: Július Kundrát
 * Reviewer: Ondřej Pešek
 * Date: 06.10.26
 * 
 * Description: 
 * 
 */

#include <stdlib.h>
#include <string.h>
#include "symtable.h"
#include "ast.h"
#include "memory.h"


typedef struct AVLNode {
    SymbolData_t data;
    struct AVLNode* left;
    struct AVLNode* right;
    int height;
} AVLNode_t;

typedef struct ScopeStackFrame {
    AVLNode_t* symtable;
    struct ScopeStackFrame* next;
} ScopeStackFrame_t;

struct ScopeStack {
    ScopeStackFrame_t* head;
};

static int max_int(int a, int b) {
    return (a > b) ? a : b;
}

static int get_height(AVLNode_t* node){
    if (!node) return 0;
    return node->height;
}

static void update_height(AVLNode_t* node){
    if (!node) return;
    node->height = 1 + max_int(get_height(node->left), get_height(node->right));
}

static int get_balance_factor(AVLNode_t* node){
    if (!node) return 0;
    return get_height(node->left) - get_height(node->right);
}