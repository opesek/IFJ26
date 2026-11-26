/**
 * 
 * Súbor: expression.c
 * Autor: Július Kundrát
 * Recenzent: Matyáš Vrňák
 * Dátum: 06.10.26
 * 
 * Popis: Tento modul spracúva výrazy pomocou precedenčnej (zdola nahor) syntaktickej analýzy. Volá ho
 * parser a načítava tokeny z lexera až do konca výrazu. Priorita a asociativita operátorov je určená
 * precedenčnou tabuľkou a výsledok sa vracia ako podstrom AST.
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

// na poradí v enume záleží kvôli kontrole binárnych operátorov!!
typedef enum { P_ADD, P_SUB, P_MUL, P_DIV, P_LT, P_LE, P_GT, P_GE, P_EQ,
    P_NEQ, P_AND, P_OR, P_NOT, P_UMINUS, P_MEMBER, P_LPAR, P_RPAR, P_ID, P_DOLLAR, P_COUNT } PrecSym_t;
    
typedef enum { R_ERR, R_LT, R_EQ, R_GT, R_ACC } PrecRel_t;


/**
 * Vygenerované pomocou AI (Claude Opus 5.5). Prompt (doslovne): "Im writing a expression parser. Can you finish this table with all operators
 * mentioned in PrecSym_t enum and format it to a readable form? I will explain priorities below:
 * 
 * Priorities from the specs (highest first):
 * (unary -, +), (*, /), (+, -), (<, <=, >, >=), (==, !=)
 * 
 * context: [prec_table with only ADD,MUL,ID,DOLLAR filled in], [PrecSym_t enum]"
 */

// Priority (zadanie, kap. 3 + BOOLTHEN): postfixový člen .id (VALMEM) > unárne -,+,! (pravá asoc.)
//   > *,/ (ľavá) > +,- (ľavá) > <,<=,>,>= (neasoc.) > ==,!= (neasoc.) > && (ľavá) > || (ľavá)
// Riadky = vrchný terminál na zásobníku, stĺpce = vstupný symbol, R_ERR = syntaktická chyba
#define E_ R_ERR
static const PrecRel_t prec_table[P_COUNT][P_COUNT] = {
    //vrch/vst.    +     -     *     /     <     <=    >     >=    ==    !=    &&    ||    !     u-    .id   (     )     i     $
    [P_ADD]    = {R_GT, R_GT, R_LT, R_LT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_SUB]    = {R_GT, R_GT, R_LT, R_LT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_MUL]    = {R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_DIV]    = {R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_LT]     = {R_LT, R_LT, R_LT, R_LT, E_,   E_,   E_,   E_,   R_GT, R_GT, R_GT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_LE]     = {R_LT, R_LT, R_LT, R_LT, E_,   E_,   E_,   E_,   R_GT, R_GT, R_GT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_GT]     = {R_LT, R_LT, R_LT, R_LT, E_,   E_,   E_,   E_,   R_GT, R_GT, R_GT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_GE]     = {R_LT, R_LT, R_LT, R_LT, E_,   E_,   E_,   E_,   R_GT, R_GT, R_GT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_EQ]     = {R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, E_,   E_,   R_GT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_NEQ]    = {R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, E_,   E_,   R_GT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_AND]    = {R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_GT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_OR]     = {R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_NOT]    = {R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_UMINUS] = {R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_LT, R_LT, R_LT, R_LT, R_GT, R_LT, R_GT},
    [P_MEMBER] = {R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, E_,   E_,   R_GT, E_,   R_GT, E_,   R_GT},
    [P_LPAR]   = {R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_EQ, R_LT, E_  },
    [P_RPAR]   = {R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, E_,   E_,   R_GT, E_,   R_GT, E_,   R_GT},
    [P_ID]     = {R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, R_GT, E_,   E_,   R_GT, E_,   R_GT, E_,   R_GT},
    [P_DOLLAR] = {R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, R_LT, E_,   R_LT, R_ACC},
};

typedef enum { ITEM_TERM, ITEM_NONTERM, ITEM_HANDLE } ItemKind_t;

typedef struct StackItem {
    ItemKind_t kind;
    PrecSym_t  sym;
    AstNode_t *node;
    TokenType_t op;
} StackItem_t;

// zásobník implementovaný pomocou dynamického poľa
typedef struct ExprStack {
    StackItem_t* items;
    size_t top;
    size_t cap;
} ExprStack_t;


// --------- Vopredné deklarácie ------------

bool is_function_call(Token_t* token);
AstNode_t* parse_function_call_wrap(Token_t* token);


static StackItem_t item_term(PrecSym_t sym, TokenType_t op, AstNode_t *leaf);
static StackItem_t item_nonterm(AstNode_t *node);
static StackItem_t item_handle(void);

static AstNode_t* new_id(Token_t* token );
static AstNode_t* new_binary(AstNode_t* left, TokenType_t op, AstNode_t* right);
static AstNode_t* new_unary(TokenType_t op, AstNode_t* right);
static bool is_binary_op(PrecSym_t sym);
static bool is_unary_op(PrecSym_t sym);


static ExprStack_t* stack_init(void){
    ExprStack_t* stack = mem_alloc(sizeof(*stack));
    stack->top = 0;
    stack->cap = 2;
    stack->items = mem_alloc(stack->cap * sizeof(StackItem_t));

    return stack;
}

static void stack_push(ExprStack_t* stack, StackItem_t item){
    if(!stack) return;
    
    // ak zásobník dosiahol kapacitu, zväčšíme ho
    if(stack->top == stack->cap){
        stack->cap *= 2;
        stack->items = mem_realloc(stack->items, stack->cap * sizeof(StackItem_t));
    }
    
    stack->items[stack->top++] = item;
} 

static StackItem_t stack_pop(ExprStack_t* stack){
    if(stack->top == 0)
        error_exit(-1, -1, "pop from empty expression stack", ERR_INTERNAL);

    return stack->items[--stack->top];
}

static void stack_insert_marker(ExprStack_t* stack, size_t idx){
    stack_push(stack, item_handle()); // vložíme pomocnú položku, aby vzniklo miesto pre marker

    // posunieme všetky položky doprava
    for(size_t i = stack->top - 1; i > idx + 1; i--)
        stack->items[i] = stack->items[i - 1];

    // vložíme marker
    stack->items[idx + 1] = item_handle();

}

static void reduce_stack(ExprStack_t* stack, Token_t* token){
    StackItem_t popped[3];
    size_t n = 0;

    // vyberieme najviac 3 položky do pomocného poľa
    while(true){
        StackItem_t item = stack_pop(stack);
        // na zarážke skončíme
        if(item.kind == ITEM_HANDLE) break;
        if((item.kind == ITEM_TERM && item.sym == P_DOLLAR) || n == 3){
            // dno zásobníka alebo chýbajúci marker
            error_exit(token->pos_y, token->pos_x, "invalid expression", ERR_SYNTAX);
        }
        popped[n++] = item;
    }

    // E -> i
    if (n == 1 && popped[0].kind == ITEM_TERM && popped[0].sym == P_ID) {
        stack_push(stack, item_nonterm(popped[0].node));
        return;
    }

    // E -> op E
    if (n == 2 && popped[1].kind == ITEM_TERM && is_unary_op(popped[1].sym)
               && popped[0].kind == ITEM_NONTERM) {
        if (popped[1].op == T_ADD)
            stack_push(stack, item_nonterm(popped[0].node));
        else
            stack_push(stack, item_nonterm(new_unary(popped[1].op, popped[0].node)));
        return;
    }

    // E -> E op E
    if (n == 3 && popped[2].kind == ITEM_NONTERM && popped[1].kind == ITEM_TERM
               && popped[0].kind == ITEM_NONTERM && is_binary_op(popped[1].sym)) {
        stack_push(stack, item_nonterm(new_binary(popped[2].node, popped[1].op, popped[0].node)));
        return;
    }

    // E -> (E)
    if (n == 3 && popped[2].kind == ITEM_TERM && popped[2].sym == P_LPAR
               && popped[1].kind == ITEM_NONTERM
               && popped[0].kind == ITEM_TERM && popped[0].sym == P_RPAR) {
        stack_push(stack, item_nonterm(popped[1].node));
        return;
    }

    // E -> ()
    if(n == 2 && popped[1].kind == ITEM_TERM && popped[1].sym == P_LPAR
               && popped[0].kind == ITEM_TERM && popped[0].sym == P_RPAR) {
        AstNode_t* unit = ast_new_node(AST_LIT_UNIT, token->pos_x, token->pos_y);
        unit->type = DT_UNIT;
        stack_push(stack, item_nonterm(unit));
        return;
    }

    // E -> E .id
    if (n == 2 && popped[1].kind == ITEM_NONTERM &&
        popped[0].kind == ITEM_TERM && popped[0].sym == P_MEMBER) {
        AstNode_t *call = popped[0].node;
        ast_list_append(&call->data.func_call.args, popped[1].node);
        stack_push(stack, item_nonterm(call));
        return;
    }

    error_exit(token->pos_y, token->pos_x, "invalid expression", ERR_SYNTAX);

}

static size_t get_top_terminal(ExprStack_t* stack){

    for(size_t i = stack->top; i-- > 0;)
        if(stack->items[i].kind == ITEM_TERM) return i;
    
    error_exit(-1, -1, "no terminal on expression stack", ERR_INTERNAL);
}

// prevedie typ aktuálneho tokenu na precedenčný symbol
static PrecSym_t token_to_index(Token_t* token){

    switch (token->type){
    case T_ADD: return P_ADD;
    case T_SUB: return P_SUB;
    case T_MUL: return P_MUL;
    case T_DIV: return P_DIV;
    case T_LT:  return P_LT;
    case T_LE:  return P_LE;
    case T_GT:  return P_GT;
    case T_GE:  return P_GE;
    case T_EQ:  return P_EQ;
    case T_NEQ: return P_NEQ;
    case T_AND: return P_AND;
    case T_OR:  return P_OR;
    case T_NOT: return P_NOT;
    case T_LPAR: return P_LPAR;
    case T_RPAR: return P_RPAR;
    case T_ID: case T_INTLIT: case T_DLIT:
    case T_STRLIT:
    case T_TRUE: case T_FALSE:
        return P_ID;
    
    case T_DOT: return P_MEMBER;

    default:
        return P_DOLLAR;
    }
}

// Pomocné funkcie na vytváranie položiek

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
    stack_push(stack, item_term(P_DOLLAR, T_EOF, NULL)); // na začiatok vložíme '$'
    size_t paren_depth = 0; // počet neuzavretých '(' v tomto výraze

    while(true){
        size_t top = get_top_terminal(stack);
        PrecSym_t in = token_to_index(cur_token);
        AstNode_t* leaf = NULL;

        // '+'/'-' je unárny, pokiaľ nestojí hneď za operandom
        // '!' túto kontrolu nepotrebuje, pretože je vždy unárny
        StackItem_t* last = &stack->items[stack->top - 1];
        bool after_operand = last->kind == ITEM_NONTERM ||
            (last->kind == ITEM_TERM && (last->sym == P_ID || last->sym == P_RPAR || last->sym == P_MEMBER));

        if ((in == P_ADD || in == P_SUB) && !after_operand)
            in = P_UMINUS;

        // ')' bez párovej '(' -> koniec výrazu
        if (in == P_RPAR && paren_depth == 0)
            in = P_DOLLAR;

        switch (prec_table[stack->items[top].sym][in]) {
        case R_LT:
            stack_insert_marker(stack, top);

            if(in == P_ID)
                leaf = new_id(cur_token);

            if(in == P_LPAR)
                paren_depth++;

            // člen .id: načítame meno člena a vytvoríme AST_FUNC_CALL s príznakom is_member,
            if(in == P_MEMBER){
                if (!after_operand) 
                    error_exit(cur_token->pos_y, cur_token->pos_x, "member without operand", ERR_SYNTAX);
                
                get_token(cur_token);
                
                if (cur_token->type != T_ID) 
                    error_exit(cur_token->pos_y, cur_token->pos_x, "expected member name", ERR_SYNTAX);

                leaf = ast_new_node(AST_FUNC_CALL, cur_token->pos_x, cur_token->pos_y);
                leaf->data.func_call.is_member = true;
                leaf->data.func_call.func_name = mem_alloc(strlen(cur_token->token_string) + 1);
                strcpy(leaf->data.func_call.func_name, cur_token->token_string);
            }

            stack_push(stack, item_term(in, cur_token->type, leaf));
            get_token(cur_token);
            break;
        case R_EQ:
            if(in == P_ID)
                leaf = new_id(cur_token);
            if(in == P_RPAR)
                paren_depth--;

            stack_push(stack, item_term(in, cur_token->type, leaf));
            get_token(cur_token);
            break;
        case R_GT:
            reduce_stack(stack, cur_token);
            break;
        case R_ACC:{
            StackItem_t result = stack->items[stack->top - 1]; // výsledné AST výrazu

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
    case T_TRUE:
        node = ast_new_node(AST_LIT_BOOL, token->pos_x, token->pos_y);
        node->type = DT_BOOL;
        node->data.literal.int_val = 1;
        return node;
    case T_FALSE:
        node = ast_new_node(AST_LIT_BOOL, token->pos_x, token->pos_y);
        node->type = DT_BOOL;
        node->data.literal.int_val = 0;
        return node;
    case T_ID:{

        // T_ID je súčasťou volania funkcie
        if(is_function_call(token)){
            node = parse_function_call_wrap(token);
            return node;
        }

        // T_ID je odkaz na premennú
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


static bool is_binary_op(PrecSym_t sym){ 
    return sym <= P_OR; 
}

static bool is_unary_op(PrecSym_t sym){
    return sym == P_UMINUS || sym == P_NOT;
}

static AstNode_t* new_binary(AstNode_t* left, TokenType_t op, AstNode_t* right){
    AstNode_t* node = ast_new_node(AST_BIN_OP, left->x, left->y);

    node->data.expr.op = op;
    node->data.expr.left = left;
    node->data.expr.right = right;
    return node;
}

static AstNode_t* new_unary(TokenType_t op, AstNode_t* right){
    AstNode_t* node = ast_new_node(AST_UN_OP, right->x, right->y);

    node->data.expr.op = op;
    node->data.expr.left = NULL;
    node->data.expr.right = right;
    return node;
}