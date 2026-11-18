/**
 * 
 * File: expression.c
 * Author: Július Kundrát
 * Reviewer: Matyáš Vrňák
 * Date: 06.10.26
 * 
 * Description: This program parses expressions after being called by "parser.c" using Recursive Descent 
 * to ensure correct operator precedence.
 * 
 */

#include <stdlib.h> 
#include <stdio.h>
#include "expression.h"
#include "token.h"
#include "lexer.h"
#include "ast.h"
#include "memory.h"

// ----- Forward Declarations -----
static AstNode_t* parse_equality(Token_t* cur_token);
static AstNode_t* parse_comparison(Token_t* cur_token);
static AstNode_t* parse_term(Token_t* cur_token);
static AstNode_t* parse_factor(Token_t* cur_token);
static AstNode_t* parse_unary(Token_t* cur_token);
static AstNode_t* parse_primary(Token_t* cur_token);

static AstNode_t* new_binary(AstNode_t* left, TokenType_t op, AstNode_t* right);
static AstNode_t* new_unary(TokenType_t op, AstNode_t* right);
static AstNode_t* new_literal(Token_t* token);
static AstNode_t* new_identifier(Token_t* token);

AstNode_t* parse_expression(Token_t* cur_token){
    return parse_equality(cur_token);
}

// ----- Parsing functions -----

static AstNode_t* parse_equality(Token_t* cur_token){
    AstNode_t* left = parse_comparison(cur_token);

    if(cur_token->type == T_EQ || cur_token->type == T_NEQ){
        TokenType_t op = cur_token->type;
        get_token(cur_token);
        AstNode_t* right = parse_comparison(cur_token);
        left = new_binary(left, op, right);
    }

    return left;
}

static AstNode_t* parse_comparison(Token_t* cur_token){
    AstNode_t* left = parse_term(cur_token);

    if(cur_token->type == T_LT || cur_token->type == T_LE || cur_token->type == T_GT || cur_token->type == T_GE){
        TokenType_t op = cur_token->type;
        get_token(cur_token);
        AstNode_t* right = parse_term(cur_token);
        left = new_binary(left, op, right);
    }

    return left;
}

static AstNode_t* parse_term(Token_t* cur_token){
    AstNode_t* left = parse_factor(cur_token);

    while(cur_token->type == T_ADD || cur_token->type == T_SUB){
        TokenType_t op = cur_token->type;
        get_token(cur_token);
        AstNode_t* right = parse_factor(cur_token);
        left = new_binary(left, op, right);
    }

    return left;
}

static AstNode_t* parse_factor(Token_t* cur_token){
    AstNode_t* left = parse_unary(cur_token);

    while(cur_token->type == T_MUL || cur_token->type == T_DIV){
        TokenType_t op = cur_token->type;
        get_token(cur_token);
        AstNode_t* right = parse_unary(cur_token);
        left = new_binary(left, op, right);
    }

    return left;
}

static AstNode_t* parse_unary(Token_t* cur_token){

    if(cur_token->type == T_SUB){
        TokenType_t op = cur_token->type;
        get_token(cur_token);
        AstNode_t* right = parse_unary(cur_token);
        return new_unary(op, right);
    }

    return parse_primary(cur_token);
}

static AstNode_t* parse_primary(Token_t* cur_token){
    if(cur_token->type == T_INTLIT || cur_token->type == T_DLIT || cur_token->type == T_STRLIT || cur_token->type == T_ULIT){
        AstNode_t* node = new_literal(cur_token);
        get_token(cur_token);
        return node;
    } 
    else if(cur_token->type == T_ID){
        AstNode_t* node = new_identifier(cur_token);
        get_token(cur_token);
        return node;
    } 
    else if(cur_token->type == T_LPAR){
        get_token(cur_token);
        AstNode_t* inner = parse_expression(cur_token);
        if(cur_token->type != T_RPAR){
            // Error: missing ')'
            return NULL;
        }
        get_token(cur_token);
        return inner;
    }
    else {
        // Error: unexpected token
        return NULL;
    }
}

static AstNode_t* new_binary(AstNode_t* left, TokenType_t op, AstNode_t* right){
    AstNode_t* node = mem_alloc(sizeof(AstNode_t));
    node->kind = AST_BIN_OP;
    node->data.expr.op = op;
    node->data.expr.left = left;
    node->data.expr.right = right;
    return node;
}

static AstNode_t* new_unary(TokenType_t op, AstNode_t* right){
    AstNode_t* node = mem_alloc(sizeof(AstNode_t));
    node->kind = AST_UN_OP;
    node->data.expr.op = op;
    node->data.expr.left = NULL;
    node->data.expr.right = right;
    return node;
}

static AstNode_t* new_literal(Token_t* token){
    AstNode_t* node = mem_alloc(sizeof(AstNode_t));
    
    // TODO change to AstNode_t* ast_new_node(AstNodeKind_t kind, int pos_x, int pos_y) function calls
    if(token->type == T_INTLIT){
        node->kind = AST_LIT_INT;
        node->x = token->pos_y;
        node->data.literal.int_val = token->val.int_val;
    } 
    else if(token->type == T_DLIT){
        node->kind = AST_LIT_DOUBLE;
        node->x = token->pos_y;
        node->data.literal.double_val = token->val.double_val;
    } 
    else if(token->type == T_STRLIT){
        node->kind = AST_LIT_STRING;
        node->x = token->pos_y;
        node->data.literal.str_val = token->val.str_val;
    }
    else if(token->type == T_ULIT){
        node->kind = AST_LIT_UNIT;
        node->x = token->pos_y;
    }

    // Error handling already done in parse_primary() func

    return node;
}

static AstNode_t* new_identifier(Token_t* token){
    AstNode_t* node = mem_alloc(sizeof(AstNode_t));

    node->kind = AST_VAR_REF;
    node->x = token->pos_y;
    node->data.var_reference.name = token->token_string;

    return node;
}
