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

static AVLNode_t* rotate_right(AVLNode_t* node){
    AVLNode_t* left = node->left;
    AVLNode_t* l_right = left->right;

    left->right = node;
    node->left = l_right;

    update_height(node);
    update_height(left);

    return left;
}

static AVLNode_t* rotate_left(AVLNode_t* node){
    AVLNode_t* right = node->right;
    AVLNode_t* r_left = right->left;

    right->left = node;
    node->right = r_left;

    update_height(node);
    update_height(right);

    return right;
}

static AVLNode_t* balance_tree(AVLNode_t* root) {
    if (!root) return NULL;

    update_height(root);
    int root_factor = get_balance_factor(root);

    // Left heavy
    if (root_factor > 1) {
        // Left-Right
        if (get_balance_factor(root->left) < 0) {
            root->left = rotate_left(root->left);
        }
        // Left-Left
        return rotate_right(root);
    }

    // Right heavy
    if (root_factor < -1) {
        // Right-Left
        if (get_balance_factor(root->right) > 0) {
            root->right = rotate_right(root->right);
        }
        // Right-Right
        return rotate_left(root);
    }

    // Already balanced
    return root;
}