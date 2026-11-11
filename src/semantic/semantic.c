/**
 *
 * File: semantic.c
 * Author: Ondřej Pešek
 * Reviewer: Július Kundrát
 * Date: 06.10.26
 *
 * Description:
 *
 */

/*

   Semantic bude resit variably aspol. Vzdy parser bude volat a semantic bude resit variable scope, scope, definici, pouziti pred deklaraci aspol, nekompatibilni operandy

*/
#include "semantic.h"
#include "../common/error.h"
#include "../common/memory.h"

// Projde seznam parametrů a vratí jejich počet
size_t semantic_parametr_count(AstNodeList_t *params)
{
   size_t count = 0;
   while (params != NULL)
   {
      count++;
      params = params->next;
   }
   return count;
}
// Z uzlu jednoho parametru precte jeho deklarovany tip
DataType_t semantic_type(AstNode_t *type)
{
   if (type == NULL)
   {
      error_exit(-1, -1, "Chybi uzel parametru", ERR_INTERNAL);
      return DT_UNKNOWN;
   }

   // zjisti jestli parser uklada parametr jako AST_DECL!!!!!!!
   if (type->kind != AST_DECL)
   {
      error_exit(type->y, -1, "Ocekavan parametr jako AST_DECL", ERR_INTERNAL);
      return DT_UNKNOWN;
   }
   if (type->data.decl.name == NULL)
   {
      error_exit(type->y, -1, "CHybí jmeno parametru", ERR_INTERNAL);
   }
   return type->data.decl.declared_type;
}

static void semantic_register_functions(AstNodeList_t *functions, SymTable *table)
{

   AstNodeList_t *current = functions;

   while (current != NULL)
   {
      AstNode_t *function = current->node;
      // Overeni uzlu funkce
      if (function == NULL)
      {
         error_exit(-1, -1, "Chybi uzel funkce", ERR_INTERNAL);
      }

      if (function->kind != AST_FUNCTION)
      {
         error_exit(function->y, -1, "Ocekavan uzel funkce", ERR_INTERNAL);
      }
      // Ziskani a kontrola jmena
      char *name = function->data.function.name;

      if (name == NULL)
      {
         error_exit(function->y, -1, "Chybi jmeno funkce", ERR_INTERNAL);
      }

      if (symtable_search(table, name) != NULL)
      {
         error_exit(function->y, -1, "Redefinice funkce", ERR_SEM_REDEF);
      }

      // Priprava zaznamu o funkci
      SymbolData symbol = {0};
      symbol.kind = SYM_FUNC;
      symbol.key = name;
      symbol.data_type = function->data.function.ret_type;
      symbol.type_known = (symbol.data_type != DT_UNKNOWN);
      symbol.func_ast_node = function;
      // Pocet parametru
      symbol.param_count = semantic_parametr_count(function->data.function.params);

      // Pamet pro pole typu parametru
      if (symbol.param_count > 0)
      {
         symbol.param_types = mem_alloc(symbol.param_count * (sizeof(DataType_t)));
      }

      AstNodeList_t *param = function->data.function.params;

      for (size_t i = 0; i < symbol.param_count; i++)
      {
         symbol.param_types[i] = semantic_type(param->node);
         param = param->next;
      }
      // lozeni pripraveneho zaznamu do tabulky
      if (!symtable_insert(table, name, symbol))
      {
         error_exit(function->y, -1, "Redefinice funkce", ERR_SEM_REDEF);
      }

      current = current->next;
   }
}

// Overi koren AST vytvori globalni tabulku a zaregitruje funkce
void semantic_analyze(AstNode_t *program_root)
{
   if (program_root == NULL)
   {
      error_exit(-1, -1, "Chybi AST programu", ERR_INTERNAL);
   }
   if (program_root->kind != AST_PROGRAM)
   {
      error_exit(-1, -1, "Kořen AST není  program", ERR_INTERNAL);
   }

   SymTable *global_func_table = symtable_init();
   semantic_register_functions(program_root->data.program.funcs, global_func_table);
}

// Vrati typ literalu
static DataType_t semantic_AST_to_sem_type(AstNode_t *node)
{
   if (node == NULL)
   {
      error_exit(-1, -1, "Chybi uzel literálu", ERR_INTERNAL);
   }

   switch (node->kind)
   {
   case AST_LIT_INT:
      return DT_INT;

   case AST_LIT_DOUBLE:
      return DT_DOUBLE;

   case AST_LIT_STRING:
      return DT_STRING;

   case AST_LIT_UNIT:
      return DT_UNIT;

   default:
      error_exit(node->y, -1, "Ocekavan literal", ERR_INTERNAL);
      return DT_UNKNOWN;
   }
}

// Overi, zda lze typ source priradit do typu target| int->double
bool semantic_can_assign(DataType_t target, DataType_t source)
{
   if (target == DT_UNKNOWN || source == DT_UNKNOWN)
   {
      return false;
   }

   else if (target == DT_DOUBLE && source == DT_INT)
   {
      return true;
   }
   else if (target == source)
   {

      return true;
   }
   else
   {
      return false;
   }
}
// Zjisti zda je typ ciselny
bool semantic_is_numeric(DataType_t target)
{
   if (target == DT_INT || target == DT_DOUBLE)
   {
      return true;
   }
   else
   {
      return false;
   }
}
// Overi typ pro unarni minus
DataType_t semantic_minus_type(DataType_t operand)
{
   if (semantic_is_numeric(operand) == true)
   {
      return operand;
   }
   else
   {
      error_exit(-1, -1, "Minus vyžaduje Int nebo Double", ERR_SEM_TYPE);
   }
}

// Urči výsledny typ operace se dvěma ciselnymi operandy
DataType_t semantic_numeric_reselt(DataType_t left, DataType_t right)
{
   if (semantic_is_numeric(left) == true && semantic_is_numeric(right) == true)
   {
      if (right == left)
      {
         return right;
      }
      else if (right == DT_DOUBLE || left == DT_DOUBLE)
      {
         return DT_DOUBLE;
      }
   }
   return DT_UNKNOWN;
}

// Dva řetězce se mohou sčítat
DataType_t semantic_plus_type(DataType_t left, DataType_t right)
{
   if (right == DT_STRING && left == DT_STRING)
   {
      return DT_STRING;
   }
   return semantic_numeric_reselt(left, right);
}
// Ověří kompatibilitu typů pro <, >, <=, >=
bool semantic_comparison(DataType_t left, DataType_t right)
{
   if ((semantic_is_numeric(left) && semantic_is_numeric(right)) || (left == DT_STRING && right == DT_STRING))
   {
      return true;
   }
   return false;
}

// Ověří kompatibilitu typů pro == a !=
bool semantic_equality(DataType_t left, DataType_t right)
{
   if ((semantic_is_numeric(left) && semantic_is_numeric(right)) || (left == right && left != DT_UNKNOWN && right != DT_UNKNOWN))
   {
      return true;
   }
   return false;
}

// Zjistí typy obou operandu a podle operatoru určí typ visledku
DataType_t semantic_check_binary(AstNode_t *node)
{
   DataType_t right_type = semantic_expesion(node->data.expr.right);
   DataType_t left_type = semantic_expesion(node->data.expr.left);

   switch (node->data.expr.op)
   {
   case T_ADD:
      if (semantic_plus_type(left_type, right_type) != DT_UNKNOWN)
      {
         return semantic_plus_type(left_type, right_type);
      }
      else
      {
         error_exit(node->y, node->x, "Nekompatibilni typy pro scitani", ERR_SEM_TYPE);
      }
   case T_SUB:
   case T_MUL:
   case T_DIV:
      if (semantic_numeric_reselt(left_type, right_type)!= DT_UNKNOWN){
         return semantic_numeric_reselt(left_type,right_type);
      }
      else
      {
         error_exit(node->y, node->x, "Nekompatibilni typy aritmetickych operavi", ERR_SEM_TYPE);
      }

   case T_LT:
   case T_GT:
   case T_LE:
   case T_GE:
      if (semantic_comparison(left_type, right_type) == true)
      {
         return DT_BOOL;
      }
      else
      {
         error_exit(node->y, node->x, "Nedaji se porovnavat", ERR_SEM_TYPE);
      }
   case T_EQ:
   case T_NEQ:
      if (semantic_equality(left_type, right_type) == true)
      {
         return DT_BOOL;
      }
      else
      {
         error_exit(node->y, node->x, "Nedaji se porovnavat", ERR_SEM_TYPE);
      }

   default:
      return DT_UNKNOWN;
   }
}

DataType_t semantic_expesion(AstNode_t *node)
{
   if (node == NULL)
   {
      error_exit(-1, -1, "Chybi uzel vyrazu", ERR_INTERNAL);
      return DT_UNKNOWN;
   }
   switch (node->kind)
   {
   case AST_LIT_INT:
   case AST_LIT_DOUBLE:
   case AST_LIT_STRING:
   case AST_LIT_UNIT:
      return semantic_AST_to_sem_type(node);

   default:
      // Dodelat-Promenne operace a volani funkci
      return DT_UNKNOWN;
   }
}

void semantic_check_declaration(AstNode_t *node, ScopeStack *scopes)
{
   if (node == NULL || scopes == NULL)
   {
      error_exit(node->y, -1, "Chybi uzel deklarace nebo rozsahy promennych", ERR_INTERNAL);
   }
   if (node->kind != AST_DECL)
   {
      error_exit(node->y, -1, "Ocekavan uzel deklarace", ERR_INTERNAL);
      return;
   }
   if (node->data.decl.name == NULL)
   {
      error_exit(node->y, -1, "Chzbí jmeno proměné", ERR_INTERNAL);
      return;
   }

   DataType_t target = node->data.decl.declared_type;
   AstNode_t *expression = node->data.decl.init_expr;
   DataType_t source = semantic_expesion(expression);

   if (source == DT_UNKNOWN)
   {
      // Dodelat
      return;
   }

   if (target == DT_UNKNOWN)
   {
      target = source;
   }
   if (!semantic_can_assign(target, source))
   {

      error_exit(node->y, -1, "chyba v typu", ERR_SEM_TYPE);
   }
   // Připrava zaznamu o promenne.
   SymbolData symbol = {0};
   symbol.kind = SYM_VAR;
   symbol.key = node->data.decl.name;
   symbol.data_type = target;
   symbol.type_known = true;
   symbol.is_mutable = node->data.decl.is_mutable;

   if (!scopestack_insert_current(scopes, symbol.key, symbol))
   {
      error_exit(node->y, -1, "Redefinice promenne v aktualnim rozsahu", ERR_SEM_REDEF);
   }
}