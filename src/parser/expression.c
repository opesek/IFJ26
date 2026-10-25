/**
 * 
 * File: expression.c
 * Author: Július Kundrát
 * Reviewer: Matyáš Vrňák
 * Date: 06.10.26
 * 
 * Description: 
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
static AstNode* parse_equality(Token* cur_token);
static AstNode* parse_comparison(Token* cur_token);
static AstNode* parse_term(Token* cur_token);
static AstNode* parse_factor(Token* cur_token);
static AstNode* parse_unary(Token* cur_token);
static AstNode* parse_primary(Token* cur_token);

static AstNode* new_binary(AstNode* left, TokenType op, AstNode* right);
static AstNode* new_unary(TokenType op, AstNode* right);
static AstNode* new_literal(Token* token);
static AstNode* new_identifier(Token* token);

AstNode* parse_expression(Token* cur_token){
    return parse_equality(cur_token);
}

// ----- Parsing functions -----

static AstNode* parse_equality(Token* cur_token){
    AstNode* left = parse_comparison(cur_token);

    if(cur_token->type == T_EQ || cur_token->type == T_NEQ){
        TokenType op = cur_token->type;
        get_token(cur_token);
        AstNode* right = parse_comparison(cur_token);
        left = new_binary(left, op, right);
    }

    return left;
}

static AstNode* parse_comparison(Token* cur_token){
    AstNode* left = parse_term(cur_token);

    if(cur_token->type == T_LT || cur_token->type == T_LE || cur_token->type == T_GT || cur_token->type == T_GE){
        TokenType op = cur_token->type;
        get_token(cur_token);
        AstNode* right = parse_term(cur_token);
        left = new_binary(left, op, right);
    }

    return left;
}

static AstNode* parse_term(Token* cur_token){
    AstNode* left = parse_factor(cur_token);

    while(cur_token->type == T_ADD || cur_token->type == T_SUB){
        TokenType op = cur_token->type;
        get_token(cur_token);
        AstNode* right = parse_factor(cur_token);
        left = new_binary(left, op, right);
    }

    return left;
}

static AstNode* parse_factor(Token* cur_token){
    AstNode* left = parse_unary(cur_token);

    while(cur_token->type == T_MUL || cur_token->type == T_DIV){
        TokenType op = cur_token->type;
        get_token(cur_token);
        AstNode* right = parse_unary(cur_token);
        left = new_binary(left, op, right);
    }

    return left;
}

static AstNode* parse_unary(Token* cur_token){

    if(cur_token->type == T_SUB){
        TokenType op = cur_token->type;
        get_token(cur_token);
        AstNode* right = parse_unary(cur_token);
        return new_unary(op, right);
    }

    return parse_primary(cur_token);
}

static AstNode* parse_primary(Token* cur_token){
    if(cur_token->type == T_INTLIT || cur_token->type == T_DLIT || cur_token->type == T_STRLIT || cur_token->type == T_ULIT){
        AstNode* node = new_literal(cur_token);
        get_token(cur_token);
        return node;
    } 
    else if(cur_token->type == T_ID){
        AstNode* node = new_identifier(cur_token);
        get_token(cur_token);
        return node;
    } 
    else if(cur_token->type == T_LPAR){
        get_token(cur_token);
        AstNode* inner = parse_expression(cur_token);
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

static AstNode* new_binary(AstNode* left, TokenType op, AstNode* right){
    AstNode* node = mem_alloc(sizeof(AstNode));
    node->kind = AST_BIN_OP;
    node->data.expr.op = op;
    node->data.expr.left = left;
    node->data.expr.right = right;
    return node;
}

static AstNode* new_unary(TokenType op, AstNode* right){
    AstNode* node = mem_alloc(sizeof(AstNode));
    node->kind = AST_UN_OP;
    node->data.expr.op = op;
    node->data.expr.left = NULL;
    node->data.expr.right = right;
    return node;
}

static AstNode* new_literal(Token* token){
    AstNode* node = mem_alloc(sizeof(AstNode));
    
    if(token->type == T_INTLIT){
        node->kind = AST_LIT_INT;
        node->line = token->pos_y;
        node->data.literal.int_val = token->val.int_val;
    } 
    else if(token->type == T_DLIT){
        node->kind = AST_LIT_DOUBLE;
        node->line = token->pos_y;
        node->data.literal.double_val = token->val.double_val;
    } 
    else if(token->type == T_STRLIT){
        node->kind = AST_LIT_STRING;
        node->line = token->pos_y;
        node->data.literal.str_val = token->val.str_val;
    }
    else if(token->type == T_ULIT){
        node->kind = AST_LIT_UNIT;
        node->line = token->pos_y;
    }

    // Error handling already done in parse_primary() func

    return node;
}

static AstNode* new_identifier(Token* token){
    AstNode* node = mem_alloc(sizeof(AstNode));

    node->kind = AST_VAR_REF;
    node->line = token->pos_y;
    node->data.var_reference.name = token->token_string;

    return node;
}
