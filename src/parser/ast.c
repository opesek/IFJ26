#include "ast.h"
#include "memory.h"

AstNode_t* ast_new_node(AstNodeKind_t kind, int pos_x, int pos_y){
    AstNode_t *node = (AstNode_t*)mem_alloc(sizeof(AstNode_t));

    if (!node){
        // TODO error handling
    }

    memset(node, 0, sizeof(AstNode_t)); // zero all the fields

    node->kind = kind;
    node->pos_x = pos_x;
    node->pos_y = pos_y;

    return node;
}

AstNodeList_t* ast_new_list(){
    AstNodeList_t *node_list = (AstNodeList_t*)mem_alloc(sizeof(AstNodeList_t));

    if (!node_list){
        // TODO error handling
        return;
    }

    memset(node_list, 0, sizeof(AstNodeList_t));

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
        (*list)->next = ast_new_list();
        return;
    }

    // Loopneme az na konec listu, nastavime node a dame nachystame nasledujici list
    AstNodeList *cur = *list;
    while (cur->next != NULL){
        cur = cur->next;
    }

    cur->node = node;
    cur->next = ast_new_list();
}