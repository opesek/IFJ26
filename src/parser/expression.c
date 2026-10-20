/**
 * 
 * File: AstNodeession.c
 * Author: Július Kundrát
 * Reviewer: Matyáš Vrňák
 * Date: 06.10.26
 * 
 * Description: 
 * 
 */

#include "expression.h"
#include "token.h"
#include "lexer.h"


AstNode* parse_expression(Token* cur_token){
    parse_equality(cur_token);
}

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

    if(cur_token->type == T_EQ || cur_token->type == T_NEQ){
        TokenType op = cur_token->type;
        get_token(cur_token);
        AstNode* right = parse_primary(cur_token);
        right = new_unary(op, right);
    }

    return parse_primary(cur_token);
}

static AstNode* parse_primary(Token* cur_token){
    if(cur_token->type == T_BOOLEAN){
        
    }
}