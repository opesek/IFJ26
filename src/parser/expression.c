/**
 * 
 * File: expression.c
 * Author: Július Kundrát
 * Reviewer: Matyáš Vrňák
 * Date: 06.10.26
 * 
 * Description: This program parses expressions after being called by "parser.c" using Precedence table
 * 
 */

#include <stdlib.h> 
#include <string.h>
#include "expression.h"
#include "token.h"
#include "lexer.h"
#include "ast.h"
#include "ifj_error.h"
#include "memory.h"

// order of enum matters for binary op check!!
typedef enum { P_ADD, P_SUB, P_MUL, P_DIV, P_LT, P_LE, P_GT, P_GE,
    P_EQ, P_NEQ, P_UMINUS, P_LPAR, P_RPAR, P_ID, P_DOLLAR, P_COUNT } PrecSym_t;
    
typedef enum { R_ERR, R_LT, R_EQ, R_GT, R_ACC } PrecRel_t;

static const PrecRel_t prec_table[P_COUNT][P_COUNT] = {
    [P_ADD]    = { [P_ADD] = R_GT, [P_MUL] = R_LT, [P_ID] = R_LT, [P_DOLLAR] = R_GT },
    [P_MUL]    = { [P_ADD] = R_GT, [P_MUL] = R_GT, [P_ID] = R_LT, [P_DOLLAR] = R_GT },
    [P_ID]     = { [P_ADD] = R_GT, [P_MUL] = R_GT, /* P_ID: err*/ [P_DOLLAR] = R_GT },
    [P_DOLLAR] = { [P_ADD] = R_LT, [P_MUL] = R_LT, [P_ID] = R_LT, [P_DOLLAR] = R_ACC },
};

typedef enum { ITEM_TERM, ITEM_NONTERM, ITEM_HANDLE } ItemKind_t;

typedef struct StackItem {
    ItemKind_t kind;
    PrecSym_t  sym;
    AstNode_t *node;
    TokenType_t op;
} StackItem_t;

// stack implemnted using dynamic array
typedef struct ExprStack {
    StackItem_t* items;
    size_t top;
    size_t cap;
} ExprStack_t;


// --------- Forward Declarations ------------

static StackItem_t item_term(PrecSym_t sym, TokenType_t op, AstNode_t *leaf);
static StackItem_t item_nonterm(AstNode_t *node);
static StackItem_t item_handle(void);

static AstNode_t* new_id(Token_t* token );
static AstNode_t* new_binary(AstNode_t* left, TokenType_t op, AstNode_t* right);
static AstNode_t* new_unary(TokenType_t op, AstNode_t* right);



static ExprStack_t* stack_init(void){
    ExprStack_t* stack = mem_alloc(sizeof(*stack));
    stack->top = 0;
    stack->cap = 2;
    stack->items = mem_alloc(stack->cap * sizeof(StackItem_t));

    return stack;
}

static void stack_push(ExprStack_t* stack, StackItem_t item){
    if(!stack) return;

    stack->top++;
    
    if(stack->top == stack->cap){
        stack->cap *= 2;
        stack->items = mem_realloc(stack->items, stack->cap * sizeof(StackItem_t));
    }
    
    stack->items[stack->top++] = item;
} 

static StackItem_t stack_pop(ExprStack_t* stack){
    if(stack->top == 0)
        error_exit(-1, -1, "pop from empty expression stack", ERR_INTERNAL);

    if(stack->top*4 < stack->cap){
        stack->cap /= 2;
        stack->items = mem_realloc(stack->items, stack->cap * sizeof(StackItem_t));
    }

    return stack->items[--stack->top];
}

static void stack_insert_marker(ExprStack_t* stack, size_t idx){
    stack_push(stack, item_handle()); // insert dummy item to make space for marker

    // shift all items to the right
    for(size_t i = stack->top - 1; i > idx + 1; i--)
        stack->items[i] = stack->items[i - 1];

    // insesrt marker
    stack->items[idx + 1] = item_handle();

}

static size_t get_top_terminal(ExprStack_t* stack){

    for(size_t i = stack->top; i-- > 0;)
        if(stack->items[i].kind == ITEM_TERM) return i;
    
    error_exit(-1, -1, "no terminal on expression stack", ERR_INTERNAL);
}

static PrecSym_t token_to_index(Token_t* token){
    if(!token) return;

    switch (token->type){
    case T_ADD: return P_ADD;
    case T_SUB: return P_SUB;
    case T_MUL: return P_MUL;
    case T_DIV: return P_DIV;
    case T_ID: case T_INTLIT: case T_DLIT:
    case T_STRLIT:
        return P_ID;

    default:
        return P_DOLLAR;
    }
}

static StackItem_t item_term(PrecSym_t sym, TokenType_t op, AstNode_t *leaf) {
    return (StackItem_t){ .kind = ITEM_TERM, .sym = sym, .op = op, .node = leaf };
}
static StackItem_t item_nonterm(AstNode_t *node) {
    return (StackItem_t){ .kind = ITEM_NONTERM, .node = node };
}
static StackItem_t item_handle(void) {
    return (StackItem_t){ .kind = ITEM_HANDLE };
}

AstNode_t* parse_expression(Token_t* cur_token){
    
    ExprStack_t* stack = stack_init();
    stack_push(stack, item_term(P_DOLLAR, T_EOF, NULL));

    while(true){
        size_t top = get_top_terminal(stack);
        PrecSym_t in = token_to_index(cur_token);
        AstNode_t* leaf = NULL;

        switch (prec_table[stack->items[top].sym][in]) {
        case R_LT:
            stack_insert_marker(stack, top);
            
            if(in == P_ID)
                leaf = new_id(cur_token);
            
            stack_push(stack, item_term(in, cur_token->type, leaf));
            get_token(cur_token);
            break;
        case R_EQ:
            if(in == P_ID)
                leaf = new_id(cur_token);
            
            stack_push(stack, item_term(in, cur_token->type, leaf));
            get_token(cur_token);
            break;
        case R_GT:
            reduce_stack(stack, cur_token);
            break;
        case R_ACC:{
            StackItem_t result = stack->items[stack->top - 1];

            if (result.kind != ITEM_NONTERM)
                error_exit(cur_token->pos_y, cur_token->pos_x, "expected expression", ERR_SYNTAX);

            mem_free(stack->items);
            mem_free(stack);
            return result.node;
        }

        default: 
            error_exit(cur_token->pos_y, cur_token->pos_x, "empty precedence table cell", ERR_SYNTAX); 
            break;
        }
    }
}

static AstNode_t* new_id(Token_t* token){
    AstNode_t* node = NULL;

    switch (token->type){
    case T_DLIT:
        node = ast_new_node(AST_LIT_DOUBLE, token->pos_x, token->pos_y);
        node->type = DT_DOUBLE;
        node->data.literal.double_val = token->val.double_val;
        return node;
    case T_INTLIT:
        node = ast_new_node(AST_LIT_INT, token->pos_x, token->pos_y);
        node->type = DT_INT;
        node->data.literal.int_val = token->val.int_val;
        return node;
    case T_STRLIT:
        node = ast_new_node(AST_LIT_STRING, token->pos_x, token->pos_y);
        node->type = DT_STRING;
        node->data.literal.str_val = token->val.str_val;
        return node;
    case T_ID:{
        node = ast_new_node(AST_VAR_REF, token->pos_x, token->pos_y);
        char *name = mem_alloc(strlen(token->token_string) + 1);
        strcpy(name, token->token_string);
        node->data.var_reference.name = name;
        return node;
    }

    default:
        error_exit(token->pos_y, token->pos_x, "unexpected token in expression", ERR_INTERNAL);
        break;
    }
}