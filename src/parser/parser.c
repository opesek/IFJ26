/**
 * 
 * File: parser.c
 * Author: Matyáš Vrňák
 * Reviewer: Adam Frýdek, Ondřej Pešek, Július Kundrát
 * Date: 06.10.26
 * 
 * Description: Syntaktický analyzátor (parser) založený na rekurzivním sestupu. Postupně čte tokeny
 * z lexeru, kontroluje syntaxi programu (import, definice funkcí, bloky, deklarace, přiřazení, if, while,
 * return a volání funkcí) a sestavuje z něj abstraktní syntaktický strom (AST). Zpracování výrazů
 * předává precedenčnímu parseru "expression.c".
 * 
 */

#include <string.h>
#include "parser.h"
#include "ast.h"
#include "ifj_error.h"
#include "token.h"
#include "lexer.h"
#include "expression.h"
#include "memory.h"

#define OK     1
#define NOK    0

typedef struct {
   Token_t token;
   Token_t peek_token;
   bool can_change;
} parser_context_t;

static char *builtin_keywords[] = {
    "print", "readLine", "readInt", "readDouble",
    "toStr", "toInt", "strLength", "substr",
    "ord", "chr", "readBoolean"
};

#define BUILTIN_KEYWORDS_LEN (sizeof(builtin_keywords)/sizeof(builtin_keywords[0]))

// Pomocna funkce na zkopirovani tokenu z src
static char *copy_token_string(char *src){
   char *dst = (char*)mem_alloc(strlen(src) + 1);
   strcpy(dst, src);
   return dst;
}

// Verejna funkce pro expression a pro me, nacte dalsi token do pameti
bool is_function_call(Token_t *token){
   if (token->type != T_ID) {
      return false;
   }
   Token_t peek;
   peek_token(&peek);
   return peek.type == T_LPAR;
}

// Zkontroluje bud novy nebo stary token a jestli hodnota sedi vrati OK a dovoly zmenit token
static int check_consume_or_skip(TokenType_t token_type, parser_context_t *ctx){
   if (ctx->can_change){
      ctx->can_change = false;
      
      get_token(&ctx->token);
   }

   if (ctx->token.type == token_type){
      ctx->can_change = true;
      return OK;
   } else{
      return NOK;
   }
}

// Nacte a zkontroluje token, jestli sedi projde, jestli ne vyhodi chybu a skonci program
static void check_and_consume(TokenType_t token_type, parser_context_t *ctx, char* msg){

   // if we've already read a token with consume_or_skip and the token didnt match, we reuse the same
   if (ctx->can_change){
      get_token(&ctx->token);
   }
   ctx->can_change = true;

   if (ctx->token.type == token_type){
      return;
   } else{
      error_exit(ctx->token.pos_y, ctx->token.pos_x, msg, ERR_SYNTAX);
   }
}

// Wrapper na parse_expression funkci at nemusi porad volat get_token a ukonci program pokud nenacte zadny expression
static AstNode_t *parse_expression_wrap(parser_context_t *ctx) {
    if (ctx->can_change) {
        get_token(&ctx->token);
    }

    AstNode_t *expr_node = parse_expression(&ctx->token);
    if (!expr_node) {
        error_exit(ctx->token.pos_y, ctx->token.pos_x, "expected expression", ERR_INTERNAL);
    }

    ctx->can_change = false;
    return expr_node;
}

static void parse_type(DataType_t *type, parser_context_t *ctx, char* msg){
   if (ctx->can_change){
      get_token(&ctx->token);
   }

   ctx->can_change = true;
      
   switch (ctx->token.type){
      case T_INT:
         *type = DT_INT;
         break;
      case T_DOUBLE:
         *type = DT_DOUBLE;
         break;
      case T_STRING:
         *type = DT_STRING;
         break;
      case T_UNIT:
         *type = DT_UNIT;
         break;
      case T_BOOLEAN:
         *type = DT_BOOL;
         break;
      default:
         error_exit(ctx->token.pos_y, ctx->token.pos_x, msg, ERR_SYNTAX);
         break;
   }
}

// Pomocna funkce na zjisteni jestli po carce nasleduje dalsi item, nebo ne
// Pokud ano vrati true a nacteny token
// Pokud ne, tak vrati false a zkonzumuje zavorku
static bool has_next_item(parser_context_t *ctx){
   if (check_consume_or_skip(T_COMMA, ctx) == OK) {
      int comma_y = ctx->token.pos_y;

      // Po carce zkontrolujeme, jestli neni koncova carka pred ')' na novem radku
      if (check_consume_or_skip(T_RPAR, ctx) == OK) {
         if (ctx->token.pos_y > comma_y) {
            return false; // platna koncova carka, ')' je zkonzumovana
         }
         error_exit(ctx->token.pos_y, ctx->token.pos_x,
                    "trailing comma requires newline before ')'", ERR_SYNTAX);
      }
      
      // Nebyla zavorka, takze vracime nacteny token
      return true;
   }

   check_and_consume(T_RPAR, ctx, "expected ',' or ')' in list");
   return false;
}

static AstNode_t *parse_var_declaration(parser_context_t *ctx){
   AstNode_t *decl_node = ast_new_node(AST_DECL, ctx->token.pos_x, ctx->token.pos_y);

   if (ctx->token.type == T_VAL){
      check_and_consume(T_VAL, ctx, "");
      decl_node->data.decl.is_mutable = false;
   } else {
      decl_node->data.decl.is_mutable = true;
      check_and_consume(T_VAR, ctx, "");
   }

   check_and_consume(T_ID, ctx, "expected identifier after 'val' or 'var'");

   decl_node->data.decl.name = copy_token_string(ctx->token.token_string);

   // Jestli existue [ : typ ], nacteme typ
   if (check_consume_or_skip(T_COL, ctx) == OK){
      parse_type(&decl_node->data.decl.decl_type, ctx, "expected type after ':'");
   } else{
      decl_node->data.decl.decl_type = DT_UNKNOWN;
   }

   check_and_consume(T_ASS, ctx, "expected '=' after variable declaration");

   decl_node->data.decl.init_expr = parse_expression_wrap(ctx);

   check_and_consume(T_EOL, ctx, "expected end of line");

   return decl_node;
}

static AstNode_t* parse_block(parser_context_t *ctx); // Forward declaration
static AstNode_t* parse_if_statement(parser_context_t *ctx){
   check_and_consume(T_IF, ctx, "expected 'if' keyword");

   int pos_x = ctx->token.pos_x, pos_y = ctx->token.pos_y;

   AstNode_t* condition_node = parse_expression_wrap(ctx);

   // Expression konci s tim ze nacte token "then", mi si ho jenom zkontrolujeme
   check_and_consume(T_THEN, ctx, "expected 'then'");

   check_and_consume(T_EOL, ctx, "expected end of line");

   check_and_consume(T_INDENT, ctx, "expected indented block");

   AstNode_t* if_block = parse_block(ctx);
   AstNode_t* else_block = NULL;   

   peek_token(&ctx->peek_token);
   if (ctx->peek_token.type == T_ELSE){
      check_and_consume(T_ELSE, ctx, "expected else keyword");

      peek_token(&ctx->peek_token);
      if (ctx->peek_token.type == T_IF){
         else_block = parse_if_statement(ctx);
      } else {
         check_and_consume(T_EOL, ctx, "expected end of line");
         check_and_consume(T_INDENT, ctx, "expected indented block");
         else_block = parse_block(ctx);
      }
   }

   AstNode_t *if_node = ast_new_node(AST_IF, pos_x, pos_y);

   if_node->data.if_stmt.condition = condition_node;
   if_node->data.if_stmt.then_block = if_block;
   if_node->data.if_stmt.else_block = else_block;

   //check_and_consume(T_EOL, ctx, "expected end of line");

   return if_node;
}

static AstNode_t* parse_while(parser_context_t *ctx){
   check_and_consume(T_WHILE, ctx, "expected 'while' keyword");

   int pos_x = ctx->token.pos_x, pos_y = ctx->token.pos_y;

   AstNode_t* condition_node = parse_expression_wrap(ctx);

   // Expression konci s tim ze nacte token "do", mi si ho jenom zkontrolujeme
   check_and_consume(T_DO, ctx, "expected 'do'");

   check_and_consume(T_EOL, ctx, "expected end of line");

   check_and_consume(T_INDENT, ctx, "expected indented block");

   AstNode_t *while_block = parse_block(ctx);

   AstNode_t *while_node = ast_new_node(AST_WHILE, pos_x, pos_y);

   while_node->data.while_stmt.condition = condition_node;
   while_node->data.while_stmt.body_block = while_block;

   //check_and_consume(T_EOL, ctx, "expected end of line");

   return while_node;
}

static AstNode_t *parse_assignment(parser_context_t *ctx){
   check_and_consume(T_ID, ctx, "expected identifier in assignment");

   AstNode_t *asgmt_node = ast_new_node(AST_ASSIGN, ctx->token.pos_x, ctx->token.pos_y);

   asgmt_node->data.assign.name = copy_token_string(ctx->token.token_string);
   
   check_and_consume(T_ASS, ctx, "expected '=' after identifier in assignment");

   asgmt_node->data.assign.value_expr = parse_expression_wrap(ctx);

   check_and_consume(T_EOL, ctx, "expected end of line");

   return asgmt_node;
}

static Builtin_t parse_builtin_type(char *func_name){
   for (int i = 0; i < (int)BUILTIN_KEYWORDS_LEN; i++){
      if (strcmp(func_name, builtin_keywords[i]) == 0){
         return (Builtin_t)(i+1);
      }
   }

   return BUILTIN_NONE;
}

static void parse_func_call_args(AstNodeList_t **args_out, parser_context_t *ctx){
   // if we have left par then we loop through parameters until we hit the right one
   check_and_consume(T_LPAR, ctx, "expected '(' after function name");
   if( check_consume_or_skip(T_RPAR, ctx) == OK){
      return;
   }

   do {
      AstNode_t *expr = parse_expression_wrap(ctx);
      ast_list_append(args_out, expr);
   } while (has_next_item(ctx));
}

static AstNode_t *parse_function_call(parser_context_t *ctx){
   check_and_consume(T_ID, ctx, "expected function name in function call");

   AstNode_t *func_node = ast_new_node(AST_FUNC_CALL, ctx->token.pos_x, ctx->token.pos_y);

   func_node->data.func_call.func_name = copy_token_string(ctx->token.token_string);

   parse_func_call_args(&func_node->data.func_call.args, ctx); 

   func_node->data.func_call.builtin_type = parse_builtin_type(func_node->data.func_call.func_name);

   // TODO EOL

   return func_node;
}

// Verejna funkce pro expression
AstNode_t *parse_function_call_wrap(Token_t *token) {
   parser_context_t local_ctx = {0};
   local_ctx.token = *token;      // T_ID uz prislo z expression.c
   local_ctx.can_change = false;  // parse_function_call pouzije toto T_ID

   AstNode_t *call_node = parse_function_call(&local_ctx);

   // Preskocime ')' a nechame ho pracovat
   // get_token(token); Expression to poresi

   return call_node;
}

static AstNode_t *parse_return(parser_context_t *ctx){
   check_and_consume(T_RETURN, ctx, "expected 'return' keyword");

   AstNode_t *ret_node = ast_new_node(AST_RETURN, ctx->token.pos_x, ctx->token.pos_y);

   if (check_consume_or_skip(T_EOL, ctx) == OK){
      ret_node->data.ret_stmt.expr = NULL;
      return ret_node;
   }

   // Mame nacteny token z check_consume_or_skip callu z predtim, zavolame rovnout 
   AstNode_t *return_expr = parse_expression_wrap(ctx);

   ret_node->data.ret_stmt.expr = return_expr;

   // Expression vraci uz nacteny token a z check and consume
   check_and_consume(T_EOL, ctx, "expected end of line");

   return ret_node;
}

static AstNode_t* parse_block(parser_context_t *ctx){
   AstNode_t *block_node = ast_new_node(AST_BLOCK, 0, 0); // position of block doesnt matter
   bool has_stmt = false; // Pro pripad prazdneho bloku

   while (1){
      if (check_consume_or_skip(T_DEDENT, ctx) == OK){
         if (!has_stmt){
            error_exit(ctx->token.pos_y, ctx->token.pos_x, "empty block is not allowed", ERR_SYNTAX);
         }
         return block_node;
      }

      // TODO is this everything?
      // We can reuse the token from the context, because if we got here we didnt consume it in the if statement above
      switch (ctx->token.type){
         // variable declaration
         case T_VAL:
         case T_VAR:{
            AstNode_t *decl_node = parse_var_declaration(ctx);
            ast_list_append(&block_node->data.block.statements, decl_node);
         } break;

         // assignment, function calls or a standalone expression
         case T_ID:{
            peek_token(&ctx->peek_token);

            AstNode_t *node = NULL;
            if (ctx->peek_token.type == T_ASS){
               node = parse_assignment(ctx);
            } else{
               node = parse_expression_wrap(ctx);

               check_and_consume(T_EOL, ctx, "expected end of line");
            }

            ast_list_append(&block_node->data.block.statements, node);
         } break;

         case T_IF:{
            AstNode_t *if_node = parse_if_statement(ctx);
            ast_list_append(&block_node->data.block.statements, if_node);
         } break;

         case T_WHILE:{
            AstNode_t *while_node = parse_while(ctx);
            ast_list_append(&block_node->data.block.statements, while_node);
         } break;

         case T_RETURN:{
            AstNode_t *return_node = parse_return(ctx);
            ast_list_append(&block_node->data.block.statements, return_node);
         } break;

         case T_TRUE:
         case T_FALSE:
         case T_NOT:
         case T_SUB:
         case T_LPAR:
         case T_DLIT:
         case T_INTLIT:
         case T_STRLIT: {
            AstNode_t *node = parse_expression_wrap(ctx);

            check_and_consume(T_EOL, ctx, "expected end of line");

            ast_list_append(&block_node->data.block.statements, node);
         } break;
         
         default :{
            error_exit(ctx->token.pos_y, ctx->token.pos_x, "unexpected token", ERR_SYNTAX);
         } break;
      }

      has_stmt = true;
      ctx->can_change = true; // Musime dovolit cteni dalsiho tokenu, kdyby bylo zamknute z predchozich pokusu
   }
}

static void parse_func_args(AstNodeList_t **args_out, parser_context_t *ctx){
   // if we have left par then we loop through parameters until we hit the right one
   check_and_consume(T_LPAR, ctx, "expected '(' after function name");
   if (check_consume_or_skip(T_RPAR, ctx) == OK){
      return;
   }
   
   do {
      check_and_consume(T_ID, ctx, "expected parameter name");

      AstNode_t *var = ast_new_node(AST_PARAM, ctx->token.pos_x, ctx->token.pos_y);
      var->data.param.name = copy_token_string(ctx->token.token_string);

      check_and_consume(T_COL, ctx, "expected ':' after parameter name");
      parse_type(&var->data.param.param_type, ctx, "expected type after ':'");

      ast_list_append(args_out, var);
   } while (has_next_item(ctx));
}

static void parse_function(AstNode_t *out_node, parser_context_t *ctx){
   check_and_consume(T_ID, ctx, "expected function name");

   // set the function name
   out_node->data.function.name = copy_token_string(ctx->token.token_string);

   parse_func_args(&out_node->data.function.params, ctx);

   if (check_consume_or_skip(T_COL, ctx) == OK){
      parse_type(&out_node->data.function.ret_type, ctx, "expected type after ':'");
   } else{
      out_node->data.function.ret_type = DT_UNKNOWN;
   }

   AstNode_t *block = NULL;

   check_and_consume(T_ASS, ctx, "expected assignment operator");

   // Zkontrolujeme jak to pokracuje a jestli to neni novy radek je to expression za rovna se
   peek_token(&ctx->peek_token);
   if (ctx->peek_token.type != T_EOL){
      block = ast_new_node(AST_BLOCK, 0, 0);

      ast_list_append(&block->data.block.statements, parse_expression_wrap(ctx));

      check_and_consume(T_EOL, ctx, "expected end of line");
   } else {
      check_and_consume(T_EOL, ctx, "expected end of line");
      check_and_consume(T_INDENT, ctx, "expected indented block");
      block = parse_block(ctx);
   }

   out_node->data.function.body_block = block;
}

static void parse_top(AstNode_t* program_tree, parser_context_t *ctx){
   // we loop through the program until lexer doesnt return EOF
   while (1){
      if (check_consume_or_skip(T_EOF, ctx) == OK){
         return;
      }

      switch (ctx->token.type){
         case T_DEF:{
            check_and_consume(T_DEF, ctx, "expected 'def' keyword");
            AstNode_t *func_node = ast_new_node(AST_FUNCTION, ctx->token.pos_x, ctx->token.pos_y);
            parse_function(func_node, ctx);
            ast_list_append(&program_tree->data.program.funcs, func_node);
         } break;
         case T_MAIN:{
            check_and_consume(T_MAIN, ctx, "expected 'main' keyword"); // jenom aby jsme vycistili token pro dalsi praci s nim
            check_consume_or_skip(T_EOL, ctx); // we need to make sure to bypass eol from lexer
            check_and_consume(T_DEF, ctx, "expected 'def' keyword"); // if main we first need to get rid of def token so we can match the functions
            AstNode_t *func_node = ast_new_node(AST_FUNCTION, ctx->token.pos_x, ctx->token.pos_y);
            func_node->data.function.is_main = true;
            parse_function(func_node, ctx);
            ast_list_append(&program_tree->data.program.funcs, func_node);
         } break;
         // TODO rozsireni
         default:{
            error_exit(ctx->token.pos_y, ctx->token.pos_x, "unexpected token", ERR_SYNTAX);
         } break;
      }
   }
}

void parser_init(parser_context_t *ctx, AstNode_t **program_tree){
   AstNode_t *node = ast_new_node(AST_PROGRAM, 0, 0);

   *program_tree = node;

   ctx->can_change = true;
}

AstNode_t* parse_program(){
   AstNode_t* program_tree = NULL;
   parser_context_t ctx = {0};

   parser_init(&ctx, &program_tree);

   // parse the import statement : import ifj26.*
   check_and_consume(T_IMPORT, &ctx, "expected import statement");

   check_and_consume(T_ID, &ctx, "expected ifj26 statement");
   if (strcmp(ctx.token.token_string, "ifj26") != 0){
      error_exit(ctx.token.pos_y, ctx.token.pos_x, "missing ifj26.* import", ERR_SYNTAX);
   }

   check_and_consume(T_DOT, &ctx, "expected '.'");
   check_and_consume(T_MUL, &ctx, "expected '*'");

   char *imprt = copy_token_string("ifj26.*");

   check_and_consume(T_EOL, &ctx, "expected end of line");

   AstNode_t *import_node = ast_new_node(AST_IMPORT, ctx.token.pos_x, ctx.token.pos_y);


   import_node->data.import.name = imprt;

   ast_list_append(&program_tree->data.program.imports, import_node);  
   
   parse_top(program_tree, &ctx);

   return program_tree;
}