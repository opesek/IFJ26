/**
 * 
 * File: ast.c
 * Author: Matyas Vrnak
 * Reviewer: Adam Frýdek, Ondřej Pešek, Július Kundrát
 * Date: 19.10.26
 * 
 * Description: Implementace funkcí pro práci s AST. Obsahuje vytváření nových uzlů a seznamů uzlů
 * a přidávání uzlu na konec seznamu.
 * 
 */

#include "ast.h"
#include "memory.h"
#include "ifj_error.h"

AstNode_t* ast_new_node(AstNodeKind_t kind, int pos_x, int pos_y){
    AstNode_t *node = (AstNode_t*)mem_alloc(sizeof(AstNode_t));

    if (node == NULL){
        error_exit(0, 0, "failed allocating memory", ERR_INTERNAL);
    }

    node->kind = kind;
    node->x = pos_x;
    node->y = pos_y;

    return node;
}

AstNodeList_t* ast_new_list(){
    AstNodeList_t *node_list = (AstNodeList_t*)mem_alloc(sizeof(AstNodeList_t));

    if (node_list == NULL){
        error_exit(-1, -1, "failed allocating memory", ERR_INTERNAL);
    }

    return node_list;
}

void ast_list_append(AstNodeList_t** list, AstNode_t* node){
    if (!node){
        // TODO error handling   
        return;
    }
    
    if (!(*list)){
        (*list) = ast_new_list();
    }

    // Jestli node == NULL nastavime node
    if (!(*list)->node){
        (*list)->node = node;
        return;
    }

    // Loopneme az na konec listu a nastavime node
    AstNodeList_t *cur = *list;
    while (cur->next != NULL){
        cur = cur->next;
    }
    
    cur->next = ast_new_list();
    cur->next->node = node;
}