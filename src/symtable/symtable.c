/**
 * 
 * File: symtable.c
 * Author: Július Kundrát
 * Reviewer: Ondřej Pešek
 * Date: 06.10.26
 * 
 * Description: This program defines all ScopeStack API functions that are being called by "semantic.c" alongside with helper functions
 * that operate the AVL Tree (Symtable) and the ScopeStack.
 * The core hierarchy includes ScopeStack, ScopeStackFrame, AVLNode. ScopeStack contains multiple ScopeStackFrames (scopes in the code) and each frame
 * contains a pointer to a next frame and a AVL Tree root (Symtable root). AVLNode has the SymbolData as its contents, which is defined in the "symtable.h"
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

// recursively updates node's height
static void update_height(AVLNode_t* node){
    if (!node) return;
    node->height = 1 + max_int(get_height(node->left), get_height(node->right));
}

// >0 : left-heavy, <0 : right-heavy, 0 : balanced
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


static AVLNode_t* create_node(const SymbolData_t* data){
    AVLNode_t* node = mem_alloc(sizeof(*node));
    node->data = *data;
    node->height = 1;

    return node;
}

// Traverse recursively, create node at the correct spot, balance tree
static AVLNode_t* insert_recursive(AVLNode_t* node, const SymbolData_t* data, bool* was_inserted){

    // Correct spot, create a node
    if (!node){
        *was_inserted = true;
        return create_node(data);
    }

    int compare = strcmp(data->key, node->data.key);

    if(compare < 0){
        node->left = insert_recursive(node->left, data, was_inserted);
    }
    else if(compare > 0){
        node->right = insert_recursive(node->right, data, was_inserted);
    }
    else{
        *was_inserted = false;
        return node;
    }

    // balance tree is node was inserted, skip balancing otherwise
    if(*was_inserted){
        return balance_tree(node);
    }
    else return node;
}

// Takes double-pointer to make rotations at the root possible
static bool symtable_insert(AVLNode_t** root, SymbolData_t* data){
    if (!root || !data || !data->key) return false;

    bool was_inserted = false;
    *root = insert_recursive(*root, data, &was_inserted);

    return was_inserted;
}

// Traverses AVL tree and returns SymbolData of the key or returns NULL if key is not found
static SymbolData_t* symtable_search(AVLNode_t* root, const char* key){
    if(!root || !key) return NULL;

    AVLNode_t* current = root;
    
    while(current){
        int compare = strcmp(key, current->data.key);
        
        if(compare < 0){
            current = current->left;
        }
        else if (compare > 0){
            current = current->right;
        }
        else{
            return &current->data;
        }
    }

    return NULL;
}

// Frees all nodes inside the AVL tree (Symtable)
static void symtable_free(AVLNode_t* root){
    if(!root) return;

    // Post order
    symtable_free(root->left);
    symtable_free(root->right);

    if (root->data.kind == SYM_FUNC){
        mem_free(root->data.as.func.param_types);
    } 
    
    mem_free(root);
}


// -----ScopeStack API Functions-----


ScopeStack_t* scopestack_init(void){
    ScopeStack_t* scope_stack = mem_alloc(sizeof(*scope_stack));
    
    return scope_stack;
}

void scopestack_push(ScopeStack_t* stack){
    if (!stack) return;

    ScopeStackFrame_t* stack_frame = mem_alloc(sizeof(*stack_frame));

    stack_frame->next = stack->head;
    stack->head = stack_frame;
}

void scopestack_pop(ScopeStack_t* stack){
    if (!stack || !stack->head) return;

    ScopeStackFrame_t* old_head = stack->head;
    stack->head = old_head->next;

    symtable_free(old_head->symtable);
    mem_free(old_head);

}

bool scopestack_insert(ScopeStack_t* stack, SymbolData_t* data){
    if(!stack || !stack->head) return false;

    return symtable_insert(&stack->head->symtable, data);
}

// Searches symtables of all frames
SymbolData_t* scopestack_lookup(ScopeStack_t* stack, const char* key){
    if (!stack || !stack->head) return NULL;

    ScopeStackFrame_t* scope_frame = stack->head;
    SymbolData_t* data = NULL;

    // Cycles every frame in the stack and perform search in it
    while(scope_frame){
        data = symtable_search(scope_frame->symtable, key);
        if(data) break;
        scope_frame = scope_frame->next;
    }

    return data;
}

// Searches symtable in the head frame
SymbolData_t* scopestack_lookup_current(ScopeStack_t* stack, const char* key){
    if (!stack || !stack->head) return NULL;
    
    ScopeStackFrame_t* scope_frame = stack->head;
    SymbolData_t* data = symtable_search(scope_frame->symtable, key);

    return data;
}

void scopestack_free(ScopeStack_t* stack){
    if(!stack) return;

    while(stack->head){
        scopestack_pop(stack);
    }
}