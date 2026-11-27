/**
 *
 * Soubor: semantic.c
 * Autor: Ondřej Pešek
 * Revizor: Július Kundrát
 * Datum: 06.10.26
 *
 * Popis: Tento soubor obsahuje funkce pro sémantickou kontrolu AST vytvořeného
 * parserem. Kontroluje deklarace, přiřazení, výrazy, definice funkcí a jejich
 * volání. Ověřuje například, zda jsou proměnné a funkce správně definované
 * a zda si datové typy odpovídají. K tomu používá rozhraní ScopeStack a
 * Symtable a při nalezení chyby ji předá společnému systému pro zpracování
 * chyb.
 *
 */

#include "semantic.h"
#include "symtable.h"
#include "ifj_error.h"
#include "memory.h"
#include <string.h>
#include <stdio.h>

// Stav sémantické kontroly jedné funkce
typedef enum {
  SEM_FUNCTION_UNCHECKED,
  SEM_FUNCTION_CHECKING,
  SEM_FUNCTION_CHECKED
} SemanticFunctionStatus_t;

typedef struct SemanticCallEdge SemanticCallEdge_t;

// Pomocné informace pro kontrolu funkcí a odvozování návratových typů
typedef struct SemanticFunctionState {
  AstNode_t *function;
  SemanticFunctionStatus_t status;
  bool has_explicit_return_type;
  struct SemanticFunctionState *caller;
  SemanticCallEdge_t *calls; // Seznam funkcí volaných z jejího těla
  bool visited;              // Pomocná značka pro procházení grafu
  struct SemanticFunctionState *next;
} SemanticFunctionState_t;

// Jedno propojení mezi volající a volanou funkcí
struct SemanticCallEdge {
  SemanticFunctionState_t *callee;
  SemanticCallEdge_t *next;
};

static SemanticFunctionState_t *semantic_function_states = NULL;
static SemanticFunctionState_t *semantic_active_function = NULL;
static size_t semantic_variable_counter = 0;
static char *semantic_create_codegen_name(void);
static SemanticFunctionState_t *
semantic_find_function_state(AstNode_t *function);

DataType_t semantic_expression(AstNode_t *node, ScopeStack_t *scopes,
                               ScopeStack_t *global_func_table);
DataType_t semantic_unary_check(AstNode_t *node, ScopeStack_t *scopes,
                                ScopeStack_t *global_func_table);
DataType_t semantic_check_binary(AstNode_t *node, ScopeStack_t *scopes,
                                 ScopeStack_t *global_func_table);
DataType_t semantic_changing_type(AstNode_t *node, ScopeStack_t *scopes);
void semantic_check_block(AstNode_t *node, ScopeStack_t *scopes,
                          ScopeStack_t *global_func_table,
                          DataType_t return_type);
void semantic_check_function(AstNode_t *node, ScopeStack_t *scopes,
                             ScopeStack_t *global_func_table);
void semantic_check_statements(AstNodeList_t *current, ScopeStack_t *scopes,
                               ScopeStack_t *global_func_table,
                               DataType_t return_type);
void semantic_check_statement(AstNode_t *node, ScopeStack_t *scopes,
                              ScopeStack_t *global_func_table,
                              DataType_t return_type);

//
// Parametry a registrace funkcí
//

// Projde seznam parametrů a vrátí jejich počet
size_t semantic_parametr_count(AstNodeList_t *params) {
  size_t count = 0;
  while (params) {
    count++;
    params = params->next;
  }
  return count;
}
// Sjednotí reprezentaci parametru a vrátí jeho deklarovaný typ
DataType_t semantic_type(AstNode_t *param) {
  if (!param) {
    error_exit(-1, -1, "parameter node is missing", ERR_INTERNAL);
  }

  // Parser zatím vytváří parametry jako deklarace.
  if (param->kind == AST_DECL) {
    // Údaje zachováme před přepsáním jiné větve unionu.
    char *name = param->data.decl.name;
    DataType_t type = param->data.decl.decl_type;

    param->kind = AST_PARAM;
    param->data.param.name = name;
    param->data.param.param_type = type;
    param->data.param.cg_name = NULL;
  }

  if (param->kind != AST_PARAM) {
    error_exit(param->y, param->x, "expected parameter node", ERR_INTERNAL);
  }

  if (param->data.param.name == NULL) {
    error_exit(param->y, param->x, "parameter name is missing", ERR_INTERNAL);
  }

  // Uživatelský parametr musí mít konkrétní deklarovaný typ
  if (param->data.param.param_type == DT_UNKNOWN ||
      param->data.param.param_type == DT_ANY) {
    error_exit(param->y, param->x, "parameter requires a concrete type",
               ERR_SEM_TYPE);
  }
  return param->data.param.param_type;
}

// Zaregistruje název, návratový typ a typy parametrů vestavěné funkce
static void semantic_register_builtin(ScopeStack_t *table, char *name,
                                      DataType_t return_type,
                                      size_t param_count,
                                      const DataType_t *param_types) {
  SymbolData_t symbol = {0};
  symbol.kind = SYM_FUNC;
  symbol.key = name;
  symbol.data_type = return_type;
  symbol.as.func.is_defined = true;
  symbol.as.func.param_count = param_count;

  if (param_count > 0) {
    symbol.as.func.param_types = mem_alloc(param_count * sizeof(DataType_t));

    for (size_t i = 0; i < param_count; i++) {
      symbol.as.func.param_types[i] = param_types[i];
    }
  }

  if (!scopestack_insert(table, &symbol)) {
    error_exit(-1, -1, "builtin registration failed", ERR_INTERNAL);
  }
}

// Zaregistruje signatury povinných vestavěných funkcí
// Zaregistruje povinné vestavěné funkce a readBoolean z BOOLTHEN
static void semantic_register_builtins(ScopeStack_t *table) {
  const DataType_t any_param[] = {DT_ANY};
  const DataType_t double_param[] = {DT_DOUBLE};
  const DataType_t string_param[] = {DT_STRING};
  const DataType_t int_param[] = {DT_INT};
  const DataType_t substr_params[] = {DT_STRING, DT_INT, DT_INT};
  const DataType_t ord_params[] = {DT_STRING, DT_INT};

  semantic_register_builtin(table, "print", DT_UNIT, 1, any_param);
  semantic_register_builtin(table, "readLine", DT_STRING, 0, NULL);
  semantic_register_builtin(table, "readInt", DT_INT, 0, NULL);
  semantic_register_builtin(table, "readDouble", DT_DOUBLE, 0, NULL);
  semantic_register_builtin(table, "toStr", DT_STRING, 1, any_param);
  semantic_register_builtin(table, "strLength", DT_INT, 1, string_param);
  semantic_register_builtin(table, "ord", DT_INT, 2, ord_params);
  semantic_register_builtin(table, "subStr", DT_STRING, 3, substr_params);
  semantic_register_builtin(table, "chr", DT_STRING, 1, int_param);
  semantic_register_builtin(table, "toInt", DT_INT, 1, double_param);
  semantic_register_builtin(table, "readBoolean", DT_BOOL, 0, NULL);
}
static void semantic_register_functions(AstNodeList_t *functions,
                                        ScopeStack_t *table) {

  AstNodeList_t *current = functions;

  while (current) {
    AstNode_t *function = current->node;
    // Ověření uzlu funkce
    if (!function) {
      error_exit(-1, -1, "missing function node", ERR_INTERNAL);
    }
    if (function->kind != AST_FUNCTION) {
      error_exit(function->y, function->x, "expected function node",
                 ERR_INTERNAL);
    }

    // Získání a kontrola jména
    char *name = function->data.function.name;

    if (!name) {
      error_exit(function->y, -1, "function name missing", ERR_INTERNAL);
    }

    // Příprava záznamu o funkci
    SymbolData_t symbol = {0};
    symbol.kind = SYM_FUNC;
    symbol.as.func.is_defined = true;
    symbol.key = name;
    symbol.data_type = function->data.function.ret_type;
    symbol.as.func.func_ast_node = function;
    // Počet parametrů
    symbol.as.func.param_count =
        semantic_parametr_count(function->data.function.params);

    // Paměť pro pole typů parametrů
    if (symbol.as.func.param_count > 0) {
      symbol.as.func.param_types =
          mem_alloc(symbol.as.func.param_count * (sizeof(DataType_t)));
    }

    AstNodeList_t *param = function->data.function.params;

    for (size_t i = 0; i < symbol.as.func.param_count; i++) {
      symbol.as.func.param_types[i] = semantic_type(param->node);
      param = param->next;
    }
    // Vložení připraveného záznamu do tabulky
    if (!scopestack_insert(table, &symbol)) {
      error_exit(function->y, -1, "redefinition of a function", ERR_SEM_REDEF);
    }

    current = current->next;
  }
}

// Ověří existenci funkce @main
AstNode_t *semantic_check_main(AstNodeList_t *function) {
  size_t main_count = 0;
  AstNode_t *main_func = NULL;
  AstNodeList_t *current = function;
  while (current) {
    AstNode_t *func = current->node;
    if (func->data.function.is_main) {
      main_count++;
      main_func = func;
    }
    current = current->next;
  }
  if (main_count == 0) {
    error_exit(-1, -1, "missing function @main", ERR_SEM_UNDEF);
  }
  if (main_count > 1) {
    error_exit(main_func->y, main_func->x, "too many @main functions",
               ERR_SEM_REDEF);
  }
  if (main_func->data.function.params != NULL) {
    error_exit(main_func->y, main_func->x,
               "function @main is not allowed to have parameters",
               ERR_SEM_ARGS);
  }
  if (main_func->data.function.ret_type != DT_UNIT &&
      main_func->data.function.ret_type != DT_UNKNOWN) {
    error_exit(main_func->y, main_func->x,
               "function @main has to have a datatype unit", ERR_SEM_TYPE);
  }
  return main_func;
}

//
// Pomocné záznamy funkcí a kontrola rekurze
//

// Připraví počáteční stav všech již registrovaných funkcí
static void semantic_init_function_states(AstNodeList_t *functions) {
  semantic_function_states = NULL;
  semantic_active_function = NULL;

  AstNodeList_t *current = functions;

  while (current) {
    SemanticFunctionState_t *state = mem_alloc(sizeof(*state));

    state->function = current->node;
    state->status = SEM_FUNCTION_UNCHECKED;
    state->caller = NULL;
    state->calls = NULL;
    state->visited = false;

    state->has_explicit_return_type =
        current->node->data.function.ret_type != DT_UNKNOWN;

    state->next = semantic_function_states;
    semantic_function_states = state;

    current = current->next;
  }
}

// Uvolní pomocné záznamy kontrolovaných funkcí jejich AST ponechá
static void semantic_free_function_states(void) {
  SemanticFunctionState_t *current = semantic_function_states;

  while (current) {
    SemanticFunctionState_t *next = current->next;
    SemanticCallEdge_t *edge = current->calls;
    while (edge != NULL) {
      SemanticCallEdge_t *next_edge = edge->next;
      mem_free(edge);
      edge = next_edge;
    }
    mem_free(current);
    current = next;
  }

  semantic_function_states = NULL;
  semantic_active_function = NULL;
}

// Zjistí zda lze přes volání dojít zpět k hledané funkci
static bool semantic_reaches_function(SemanticFunctionState_t *current,
                                      SemanticFunctionState_t *target) {
  if (current->visited) {
    return false;
  }

  current->visited = true;
  SemanticCallEdge_t *edge = current->calls;

  while (edge != NULL) {
    if (edge->callee == target ||
        semantic_reaches_function(edge->callee, target)) {
      return true;
    }

    edge = edge->next;
  }

  return false;
}

// Funkce zapojená do rekurze musí mít explicitní návratový typ
static void semantic_check_recursion(void) {
  SemanticFunctionState_t *function = semantic_function_states;

  while (function != NULL) {
    if (!function->has_explicit_return_type) {
      // Každé hledání potřebuje vlastní čisté značky návštěv
      SemanticFunctionState_t *current = semantic_function_states;

      while (current != NULL) {
        current->visited = false;
        current = current->next;
      }

      if (semantic_reaches_function(function, function)) {
        error_exit(function->function->y, function->function->x,
                   "recursive function requires an explicit return type",
                   ERR_SEM_TYPE);
      }
    }

    function = function->next;
  }
}

//
// Hlavní průchod sémantické analýzy
//

// Zaregistruje funkce, zkontroluje jejich těla a ověří vstupní funkci
void semantic_analyze(AstNode_t *program_root) {
  if (program_root == NULL) {
    error_exit(-1, -1, "missing AstNode of program", ERR_INTERNAL);
  }
  if (program_root->kind != AST_PROGRAM) {
    error_exit(-1, -1, "ast root isn't program node", ERR_INTERNAL);
  }

  semantic_variable_counter = 0;

  ScopeStack_t *global_func_table = scopestack_init();
  scopestack_push(global_func_table);

  semantic_register_builtins(global_func_table);
  semantic_register_functions(program_root->data.program.funcs,
                              global_func_table);

  AstNode_t *main_func = semantic_check_main(program_root->data.program.funcs);
  semantic_init_function_states(program_root->data.program.funcs);

  ScopeStack_t *scopes = scopestack_init();
  AstNodeList_t *current = program_root->data.program.funcs;

  while (current != NULL) {
    semantic_check_function(current->node, scopes, global_func_table);
    current = current->next;
  }

  semantic_check_recursion();

  if (main_func->data.function.ret_type != DT_UNIT) {
    error_exit(main_func->y, main_func->x,
               "function @main has to have a datatype unit", ERR_SEM_TYPE);
  }

  semantic_free_function_states();
  scopestack_free(scopes);
  scopestack_free(global_func_table);
}

//
// Datové typy kompatibilita a implicitní konverze
//

// Vrátí typ literálu
static DataType_t semantic_AST_to_sem_type(AstNode_t *node) {
  if (node == NULL) {
    error_exit(-1, -1, "missing literal node", ERR_INTERNAL);
  }

  switch (node->kind) {
  case AST_LIT_INT:
    return DT_INT;

  case AST_LIT_DOUBLE:
    return DT_DOUBLE;

  case AST_LIT_STRING:
    return DT_STRING;

  case AST_LIT_UNIT:
    return DT_UNIT;
  case AST_LIT_BOOL:
    return DT_BOOL;

  default:
    error_exit(node->y, -1, "expected literal", ERR_INTERNAL);
    return DT_UNKNOWN;
  }
}

// Ověří kompatibilitu přiřazení včetně převodu Int na Double
bool semantic_can_assign(DataType_t target, DataType_t source) {
  if (target == DT_UNKNOWN || source == DT_UNKNOWN) {
    return false;
  }

  else if (target == DT_DOUBLE && source == DT_INT) {
    return true;
  } else if (target == source) {

    return true;
  } else {
    return false;
  }
}
// Zjistí zda je typ číselný
bool semantic_is_numeric(DataType_t target) {
  if (target == DT_INT || target == DT_DOUBLE) {
    return true;
  } else {
    return false;
  }
}
// Ověří typ pro unární minus
DataType_t semantic_minus_type(DataType_t operand) {
  if (semantic_is_numeric(operand) == true) {
    return operand;
  } else {
    error_exit(-1, -1, "minus requires Int or Double", ERR_SEM_TYPE);
  }
}

// Určí výsledný typ operace se dvěma číselnými operandy
DataType_t semantic_numeric_result(DataType_t left, DataType_t right) {
  if (semantic_is_numeric(left) == true && semantic_is_numeric(right) == true) {
    if (right == DT_DOUBLE || left == DT_DOUBLE) {
      return DT_DOUBLE;
    }
    return DT_INT;
  }
  return DT_UNKNOWN;
}

// Dva řetězce se mohou sčítat
DataType_t semantic_plus_type(DataType_t left, DataType_t right) {
  if (right == DT_STRING && left == DT_STRING) {
    return DT_STRING;
  }
  return semantic_numeric_result(left, right);
}
// Ověří kompatibilitu typů pro <, >, <=, >=
bool semantic_comparison(DataType_t left, DataType_t right) {
  if ((semantic_is_numeric(left) && semantic_is_numeric(right)) ||
      (left == DT_STRING && right == DT_STRING)) {
    return true;
  }
  return false;
}

// Ověří kompatibilitu typů pro == a !=
bool semantic_equality(DataType_t left, DataType_t right) {
  if (left == DT_UNKNOWN || right == DT_UNKNOWN) {
    return false;
  }

  if ((semantic_is_numeric(left) && semantic_is_numeric(right))) {
    return true;
  }
  return left == right;
}
// Obalí výraz uzlem pro převod z Int na Double.
AstNode_t *semantic_int_to_double(AstNode_t *expression) {
  AstNode_t *conversion =
      ast_new_node(AST_INT2FLOAT, expression->x, expression->y);

  conversion->type = DT_DOUBLE;
  conversion->data.conv.operand = expression;
  return conversion;
}

//
// Binární a unární operátory
//

// Zjistí typy obou operandů a podle operátoru určí typ výsledku
DataType_t semantic_check_binary(AstNode_t *node, ScopeStack_t *scopes,
                                 ScopeStack_t *global_func_table) {
  DataType_t left_type =
      semantic_expression(node->data.expr.left, scopes, global_func_table);
  DataType_t right_type =
      semantic_expression(node->data.expr.right, scopes, global_func_table);

  // Pokud je jeden operand Int a druhý Double převedeme Int na Double
  if (left_type == DT_INT && right_type == DT_DOUBLE) {
    node->data.expr.left = semantic_int_to_double(node->data.expr.left);
    left_type = DT_DOUBLE;
  } else if (left_type == DT_DOUBLE && right_type == DT_INT) {
    node->data.expr.right = semantic_int_to_double(node->data.expr.right);
    right_type = DT_DOUBLE;
  }

  DataType_t result = DT_UNKNOWN;

  switch (node->data.expr.op) {
  case T_ADD:
    result = semantic_plus_type(left_type, right_type);
    if (result == DT_UNKNOWN) {
      error_exit(node->y, node->x, "uncompatible types for addition",
                 ERR_SEM_TYPE);
    }
    return result;

  case T_SUB:
  case T_MUL:
  case T_DIV:
    result = semantic_numeric_result(left_type, right_type);
    if (result == DT_UNKNOWN) {
      error_exit(node->y, node->x, "uncompatible type of arithmetic operations",
                 ERR_SEM_TYPE);
    }
    return result;

  case T_LT:
  case T_GT:
  case T_LE:
  case T_GE:
    if (!semantic_comparison(left_type, right_type)) {
      error_exit(node->y, node->x, "types are uncomparable", ERR_SEM_TYPE);
    }
    return DT_BOOL;

  case T_EQ:
  case T_NEQ:
    if (!semantic_equality(left_type, right_type)) {
      error_exit(node->y, node->x, "types are uncomparable", ERR_SEM_TYPE);
    }
    return DT_BOOL;

  case T_AND:
  case T_OR:
    if (left_type != DT_BOOL || right_type != DT_BOOL) {
      error_exit(node->y, node->x, "logical operators require Boolean operands",
                 ERR_SEM_TYPE);
    }

    return DT_BOOL;

  default:
    error_exit(node->y, node->x, "unsupported binary operator", ERR_INTERNAL);
    return DT_UNKNOWN;
  }
}
// Zkontroluje typ operandu unárních operátorů +, - a !
DataType_t semantic_unary_check(AstNode_t *node, ScopeStack_t *scopes,
                                ScopeStack_t *global_func_table) {
  if (node == NULL || scopes == NULL || global_func_table == NULL) {
    error_exit(-1, -1, "unary expression or scope stack is missing",
               ERR_INTERNAL);
    return DT_UNKNOWN;
  }
  if (node->data.expr.left != NULL && node->data.expr.right != NULL) {
    error_exit(node->y, node->x, "unary expression has two operands",
               ERR_INTERNAL);
    return DT_UNKNOWN;
  }
  AstNode_t *operand = node->data.expr.right;

  if (!operand) {
    error_exit(node->y, node->x, "unary operand is missing", ERR_INTERNAL);
    return DT_UNKNOWN;
  }

  if (node->data.expr.op != T_SUB && node->data.expr.op != T_ADD &&
      node->data.expr.op != T_NOT) {
    error_exit(node->y, node->x, "unsupported unary operator", ERR_INTERNAL);
    return DT_UNKNOWN;
  }

  DataType_t operand_type =
      semantic_expression(operand, scopes, global_func_table);

  if (node->data.expr.op == T_NOT) {
    if (operand_type != DT_BOOL) {
      error_exit(node->y, node->x, "logical negation requires Boolean",
                 ERR_SEM_TYPE);
    }

    return DT_BOOL;
  }

  return semantic_minus_type(operand_type);
}

//
// Odkazy na proměnné, volání funkcí a vyhodnocení typů výrazů
//

// Vyhledá proměnnou a vrátí její typ např. typ x ve výrazu x + 1.
DataType_t semantic_changing_type(AstNode_t *node, ScopeStack_t *scopes) {
  char *name = node->data.var_reference.name;
  SymbolData_t *symbol = scopestack_lookup(scopes, name);
  if (!symbol || symbol->kind != SYM_VAR) {
    error_exit(node->y, node->x, "using undefined variable", ERR_SEM_UNDEF);
  }
  node->data.var_reference.cg_name = symbol->codegen_name;
  return symbol->data_type;
}

// Podle názvu vrátí označení vestavěné funkce pro generátor
static Builtin_t semantic_builtin_type(const char *name) {
  static const struct {
    const char *name;
    Builtin_t type;
  } builtins[] = {{"print", BUILTIN_PRINT},
                  {"readLine", BUILTIN_READLINE},
                  {"readInt", BUILTIN_READINT},
                  {"readDouble", BUILTIN_READDOUBLE},
                  {"toStr", BUILTIN_TOSTR},
                  {"toInt", BUILTIN_TOINT},
                  {"strLength", BUILTIN_STRLENGTH},
                  {"subStr", BUILTIN_SUBSTR},
                  {"ord", BUILTIN_ORD},
                  {"chr", BUILTIN_CHR},
                  {"readBoolean", BUILTIN_READBOOLEAN}};

  size_t count = sizeof(builtins) / sizeof(builtins[0]);

  for (size_t i = 0; i < count; i++) {
    if (strcmp(name, builtins[i].name) == 0) {
      return builtins[i].type;
    }
  }

  return BUILTIN_NONE;
}

// Zapamatuje si že právě kontrolovaná funkce volá jinou funkci
static void semantic_record_function_call(AstNode_t *function) {
  SemanticFunctionState_t *caller = semantic_active_function;
  SemanticFunctionState_t *callee = semantic_find_function_state(function);

  if (!caller) {
    error_exit(function->y, function->x, "active calling function is missing",
               ERR_INTERNAL);
    return;
  }

  // Stejné propojení stačí uložit jednou
  SemanticCallEdge_t *current = caller->calls;

  while (current) {
    if (current->callee == callee)
      return;
    current = current->next;
  }

  SemanticCallEdge_t *edge = mem_alloc(sizeof(*edge));
  edge->callee = callee;
  edge->next = caller->calls;
  caller->calls = edge;
}

static DataType_t semantic_member_call(AstNode_t *node, ScopeStack_t *scopes,
                                       ScopeStack_t *global_func_table) {
  AstNodeList_t *args = node->data.func_call.args;

  if (!args || !args->node || args->next) {
    error_exit(node->y, node->x, "invalid member call receiver", ERR_INTERNAL);
    return DT_UNKNOWN;
  }

  struct {
    char *name;
    DataType_t receiver_type;
    DataType_t result_type;
    Builtin_t builtin;
  } members[] = {{"toString", DT_ANY, DT_STRING, BUILTIN_TOSTR},
                 {"toInt", DT_DOUBLE, DT_INT, BUILTIN_TOINT},
                 {"floor", DT_DOUBLE, DT_DOUBLE, BUILTIN_FLOOR},
                 {"length", DT_STRING, DT_INT, BUILTIN_STRLENGTH}};

  DataType_t receiver_type =
      semantic_expression(args->node, scopes, global_func_table);

  if (receiver_type != DT_INT && receiver_type != DT_DOUBLE &&
      receiver_type != DT_STRING && receiver_type != DT_UNIT &&
      receiver_type != DT_BOOL) {
    error_exit(node->y, node->x, "Cannot determine member receiver type",
               ERR_SEM_TYPE);
    return DT_UNKNOWN;
  }
  size_t count = 4;

  for (size_t i = 0; i < count; i++) {
    if (strcmp(node->data.func_call.func_name, members[i].name) != 0) {
      continue;
    }

    if (members[i].receiver_type != DT_ANY &&
        receiver_type != members[i].receiver_type) {
      error_exit(node->y, node->x, "incompatible member receiver type",
                 ERR_SEM_TYPE);
      return DT_UNKNOWN;
    }

    node->data.func_call.builtin_type = members[i].builtin;
    node->type = members[i].result_type;
    return node->type;
  }

  error_exit(node->y, node->x, "unknown member", ERR_SEM_UNDEF);
  return DT_UNKNOWN;
}

// Ověří existenci funkce počet a typy argumentů a vrátí návratový typ
DataType_t semantic_function_call(AstNode_t *node, ScopeStack_t *scopes,
                                  ScopeStack_t *global_func_table) {
  if (!node || !scopes || !global_func_table) {
    error_exit(-1, -1, "function call or scope stack is missing", ERR_INTERNAL);
    return DT_UNKNOWN;
  }

  if (node->kind != AST_FUNC_CALL || node->data.func_call.func_name == NULL) {
    error_exit(node->y, node->x, "invalid function call node", ERR_INTERNAL);
    return DT_UNKNOWN;
  }
  if (node->data.func_call.is_member) {
    return semantic_member_call(node, scopes, global_func_table);
  }

  char *name = node->data.func_call.func_name;
  SymbolData_t *symbol = scopestack_lookup(global_func_table, name);

  if (!symbol || symbol->kind != SYM_FUNC) {
    error_exit(node->y, node->x, "called function does not exist",
               ERR_SEM_UNDEF);
    return DT_UNKNOWN;
  }

  size_t arg_count = semantic_parametr_count(node->data.func_call.args);

  if (arg_count != symbol->as.func.param_count) {
    error_exit(node->y, node->x, "wrong number of arguments", ERR_SEM_ARGS);
    return DT_UNKNOWN;
  }

  // Argumenty kontrolujeme postupně zleva doprava
  AstNodeList_t *argument = node->data.func_call.args;

  for (size_t i = 0; i < arg_count; i++) {
    DataType_t source =
        semantic_expression(argument->node, scopes, global_func_table);
    DataType_t target = symbol->as.func.param_types[i];

    bool compatible = semantic_can_assign(target, source);
    if (target == DT_ANY) {
      compatible = source == DT_INT || source == DT_DOUBLE ||
                   source == DT_STRING || source == DT_UNIT ||
                   source == DT_BOOL;
    }

    if (!compatible) {
      error_exit(argument->node->y, argument->node->x,
                 "incompatible argument type", ERR_SEM_ARGS);
      return DT_UNKNOWN;
    }

    // Pokud parametr očekává Double, převedeme celočíselný argument.
    if (target == DT_DOUBLE && source == DT_INT) {
      argument->node = semantic_int_to_double(argument->node);
    }
    argument = argument->next;
  }

  AstNode_t *function = symbol->as.func.func_ast_node;
  node->data.func_call.builtin_type = BUILTIN_NONE;

  // Vestavěná funkce nemá tělo v AST
  if (!function) {
    Builtin_t builtin = semantic_builtin_type(name);

    if (builtin == BUILTIN_NONE) {
      error_exit(node->y, node->x, "function AST is missing", ERR_INTERNAL);
      return DT_UNKNOWN;
    }
    node->data.func_call.builtin_type = builtin;
    return symbol->data_type;
  }

  semantic_record_function_call(function);

  // Volaná funkce nesmí vidět lokální proměnné volajícího
  ScopeStack_t *function_scopes = scopestack_init();

  // Kontrola těla odvodí návratový typ a ověří případnou rekurzi
  semantic_check_function(function, function_scopes, global_func_table);

  scopestack_free(function_scopes);

  if (symbol->data_type == DT_UNKNOWN) {
    error_exit(node->y, node->x, "cannot determine called function return type",
               ERR_SEM_TYPE);
    return DT_UNKNOWN;
  }

  return symbol->data_type;
}

// Podle druhu výrazu zavolá odpovídající kontrolu a vrátí jeho typ
DataType_t semantic_expression(AstNode_t *node, ScopeStack_t *scopes,
                               ScopeStack_t *global_func_table) {
  if (!node) {
    error_exit(-1, -1, "missing expression node", ERR_INTERNAL);
    return DT_UNKNOWN;
  }
  switch (node->kind) {
  case AST_LIT_INT:
  case AST_LIT_DOUBLE:
  case AST_LIT_STRING:
  case AST_LIT_UNIT:
  case AST_LIT_BOOL:
    node->type = semantic_AST_to_sem_type(node);
    return node->type;
  case AST_BIN_OP:
    node->type = semantic_check_binary(node, scopes, global_func_table);
    return node->type;
  case AST_UN_OP:
    node->type = semantic_unary_check(node, scopes, global_func_table);
    return node->type;
  case AST_VAR_REF:
    node->type = semantic_changing_type(node, scopes);
    return node->type;
  case AST_FUNC_CALL:
    node->type = semantic_function_call(node, scopes, global_func_table);
    return node->type;

  default:
    error_exit(node->y, node->x, "unsupported expression node", ERR_INTERNAL);
    return DT_UNKNOWN;
  }
}

//
// Deklarace a přiřazení proměnných
//

// Vytvoří jedinečné jméno proměnné pro generátor kódu
static char *semantic_create_codegen_name(void) {
  size_t id = semantic_variable_counter++;
  int length = snprintf(NULL, 0, "var_%zu", id);

  if (length < 0) {
    error_exit(-1, -1, "cannot create variable name", ERR_INTERNAL);
    return NULL;
  }

  char *name = mem_alloc((size_t)length + 1);
  snprintf(name, (size_t)length + 1, "var_%zu", id);

  return name;
}

// Zkontroluje inicializaci určí typ proměnné a vloží ji do aktuálního rozsahu
void semantic_check_declaration(AstNode_t *node, ScopeStack_t *scopes,
                                ScopeStack_t *global_func_table) {
  if (node->data.decl.name == NULL) {
    error_exit(node->y, -1, "variable name missing", ERR_INTERNAL);
    return;
  }

  DataType_t target = node->data.decl.decl_type;
  AstNode_t *expression = node->data.decl.init_expr;
  DataType_t source =
      semantic_expression(expression, scopes, global_func_table);

  // Deklarace potřebuje známý typ inicializačního výrazu.
  if (source == DT_UNKNOWN) {
    error_exit(node->y, node->x, "cannot determine initializer type",
               ERR_SEM_TYPE);
    return;
  }

  if (target == DT_UNKNOWN) {
    target = source;
  }
  if (!semantic_can_assign(target, source)) {

    error_exit(node->y, -1, "incompatible assignment type", ERR_SEM_TYPE);
  }
  // Když proměnná očekává double tak převede celočíselný výraz
  if (target == DT_DOUBLE && source == DT_INT) {
    node->data.decl.init_expr = semantic_int_to_double(expression);
  }
  // Uloží výsledný typ proměnné do AST
  node->data.decl.decl_type = target;
  // Příprava záznamu o proměnné.
  SymbolData_t symbol = {0};
  symbol.kind = SYM_VAR;
  symbol.key = node->data.decl.name;
  symbol.codegen_name =
      semantic_create_codegen_name(); // Stejné interní jméno uložíme do tabulky
                                      // i deklarace v AST
  node->data.decl.cg_name = symbol.codegen_name;
  symbol.data_type = target;
  symbol.as.var.is_init = true;
  symbol.as.var.is_mutable = node->data.decl.is_mutable;

  if (!scopestack_insert(scopes, &symbol)) {
    error_exit(node->y, -1, "redefinition of a variable in active scope",
               ERR_SEM_REDEF);
  }
}
// Zkontroluje přiřazení nové hodnoty do existující proměnné
void semantic_check_variable_assignment(AstNode_t *node, ScopeStack_t *scopes,
                                        ScopeStack_t *global_func_table) {
  char *name = node->data.assign.name;
  AstNode_t *expression = node->data.assign.value_expr;
  SymbolData_t *symbol = scopestack_lookup(scopes, name);
  if (symbol == NULL) {
    error_exit(node->y, node->x, "variable is undefined", ERR_SEM_UNDEF);
  }
  if (symbol->kind != SYM_VAR) {
    error_exit(node->y, node->x, "identifier is not a variable", ERR_SEM_UNDEF);
  }
  if (!symbol->as.var.is_mutable) {
    error_exit(node->y, node->x, "variable is immutable", ERR_SEM_MUT);
  }
  DataType_t target = symbol->data_type;
  DataType_t source =
      semantic_expression(expression, scopes, global_func_table);
  node->data.assign.cg_name = symbol->codegen_name;
  if (!semantic_can_assign(target, source)) {
    error_exit(node->y, node->x,
               "expression type is incompatible with variable type",
               ERR_SEM_TYPE);
  }
  // Převede int na double
  if (target == DT_DOUBLE && source == DT_INT) {
    node->data.assign.value_expr = semantic_int_to_double(expression);
  }
  return;
}

//
// Příkazy, bloky a řízení toku
//

// Postupně zkontroluje příkazy v seznamu, rozsah už musí existovat
void semantic_check_statements(AstNodeList_t *current, ScopeStack_t *scopes,
                               ScopeStack_t *global_func_table,
                               DataType_t return_type) {
  while (current) {
    semantic_check_statement(current->node, scopes, global_func_table,
                             return_type);
    current = current->next;
  }
}

// Vytvoří lokální rozsah zkontroluje příkazy bloku a rozsah následně odstraní
void semantic_check_block(AstNode_t *node, ScopeStack_t *scopes,
                          ScopeStack_t *global_func_table,
                          DataType_t return_type) {
  if (!node || !scopes) {
    error_exit(-1, -1, "missing block node or scope stack", ERR_INTERNAL);
  }
  if (node->kind != AST_BLOCK) {
    error_exit(node->y, node->x, "expected node block", ERR_INTERNAL);
  }
  scopestack_push(scopes);
  semantic_check_statements(node->data.block.statements, scopes,
                            global_func_table, return_type);
  scopestack_pop(scopes);
}
// Kontroluje podmínku if a obě jeho větve
void semantic_if_check(AstNode_t *node, ScopeStack_t *scopes,
                       ScopeStack_t *global_func_table,
                       DataType_t return_type) {
  AstNode_t *condition = node->data.if_stmt.condition;
  DataType_t if_type =
      semantic_expression(condition, scopes, global_func_table);

  if (if_type != DT_BOOL) {
    error_exit(node->y, node->x, "condition has to be boolean type",
               ERR_SEM_TYPE);
  }
  semantic_check_block(node->data.if_stmt.then_block, scopes, global_func_table,
                       return_type);

  if (node->data.if_stmt.else_block) {
    AstNode_t *else_node = node->data.if_stmt.else_block;

    if (else_node->kind == AST_IF) {
      AstNode_t *block = ast_new_node(AST_BLOCK, else_node->x, else_node->y);

      ast_list_append(&block->data.block.statements, else_node);
      node->data.if_stmt.else_block = block;
    }

    semantic_check_block(node->data.if_stmt.else_block, scopes,
                         global_func_table, return_type);
  }
}

// Kontroluje podmínku while a jeho tělo
void semantic_while_check(AstNode_t *node, ScopeStack_t *scopes,
                          ScopeStack_t *global_func_table,
                          DataType_t return_type) {
  AstNode_t *condition = node->data.while_stmt.condition;
  DataType_t while_type =
      semantic_expression(condition, scopes, global_func_table);

  if (while_type != DT_BOOL) {
    error_exit(node->y, node->x, "while condition has to be boolean type",
               ERR_SEM_TYPE);
  }
  semantic_check_block(node->data.while_stmt.body_block, scopes,
                       global_func_table, return_type);
}

// Zkontroluje typ výrazu vráceného příkazem return
void semantic_check_return(AstNode_t *node, ScopeStack_t *scopes,
                           ScopeStack_t *global_func_table,
                           DataType_t return_type) {
  if (!node || !scopes || !global_func_table) {
    error_exit(-1, -1, "return or scope stack is missing", ERR_INTERNAL);
  }

  // Funkce obsahující return musí mít uvedený návratový typ
  if (return_type == DT_UNKNOWN) {
    error_exit(node->y, node->x,
               "function with return has to have a return datatype",
               ERR_SEM_TYPE);
  }

  AstNode_t *expression = node->data.ret_stmt.expr;
  // Return bez výrazu může být jen u Unit
  if (!expression) {
    if (return_type != DT_UNIT) {
      error_exit(node->y, node->x, "return without a value requires Unit",
                 ERR_SEM_TYPE);
    }
    return;
  }
  DataType_t source =
      semantic_expression(expression, scopes, global_func_table);

  if (return_type ==
      DT_UNIT) // U funkce s explicitním typem Unit se hodnota zahodí
  {
    return;
  }

  if (!semantic_can_assign(return_type, source)) {
    error_exit(node->y, node->x, "Typ vraceneho vyrazu neodpovida typu funkce",
               ERR_SEM_TYPE);
  }
  // Převede int na double
  if (return_type == DT_DOUBLE && source == DT_INT) {
    node->data.ret_stmt.expr = semantic_int_to_double(expression);
  }
}

// Podle druhu příkazu zavolá odpovídající kontrolu
void semantic_check_statement(AstNode_t *node, ScopeStack_t *scopes,
                              ScopeStack_t *global_func_table,
                              DataType_t return_type) {
  if (!node || !scopes) {
    error_exit(-1, -1, "missing statement of scope range", ERR_INTERNAL);
  }
  switch (node->kind) {
  case AST_DECL:
    semantic_check_declaration(node, scopes, global_func_table);
    break;
  case AST_ASSIGN:
    semantic_check_variable_assignment(node, scopes, global_func_table);
    break;
  case AST_BLOCK:
    semantic_check_block(node, scopes, global_func_table, return_type);
    break;
  case AST_IF:
    semantic_if_check(node, scopes, global_func_table, return_type);
    break;
  case AST_WHILE:
    semantic_while_check(node, scopes, global_func_table, return_type);
    break;
  case AST_RETURN:
    semantic_check_return(node, scopes, global_func_table, return_type);
    break;

  default:
    semantic_expression(node, scopes, global_func_table);
    break;
  }
}

//
// Parametry v lokálním rozsahu a návratové cesty funkcí
//

// Vloží parametry funkce do aktuálního rozsahu jako neměnitelné proměnné
static void semantic_register_parameters(AstNodeList_t *params,
                                         ScopeStack_t *scopes) {
  AstNodeList_t *current = params;

  while (current != NULL) {
    AstNode_t *param = current->node;

    SymbolData_t symbol = {0};
    symbol.kind = SYM_VAR;
    symbol.data_type = semantic_type(param);
    symbol.key = param->data.param.name;
    symbol.codegen_name = semantic_create_codegen_name();
    param->data.param.cg_name = symbol.codegen_name;

    symbol.as.var.is_mutable = false;
    symbol.as.var.is_init = true;

    if (!scopestack_insert(scopes, &symbol)) {
      error_exit(param->y, param->x, "duplicate parameter name", ERR_SEM_REDEF);
    }

    current = current->next;
  }
}

// Vrátí typ výsledku bloku a přes last zpřístupní jeho poslední příkaz
static DataType_t semantic_block_result(AstNode_t *body, AstNodeList_t **last) {
  *last = body->data.block.statements;

  if (*last == NULL) {
    return DT_UNIT;
  }

  while ((*last)->next) {
    *last = (*last)->next;
  }

  switch ((*last)->node->kind) {
  case AST_DECL:
  case AST_ASSIGN:
  case AST_WHILE:
    return DT_UNIT;

  case AST_BLOCK: {
    AstNode_t *nested_block = (*last)->node;
    return semantic_block_result(nested_block, last);
  }

  case AST_IF:
  case AST_RETURN:

    return DT_UNKNOWN;

  default:
    return (*last)->node->type;
  }
}

// Uloží odvozený návratový typ do AST i tabulky funkcí
static void semantic_set_return_type(AstNode_t *function,
                                     DataType_t result_type,
                                     ScopeStack_t *global_func_table) {
  SymbolData_t *symbol =
      scopestack_lookup(global_func_table, function->data.function.name);

  if (!symbol) {
    error_exit(function->y, function->x, "registered function is missing",
               ERR_INTERNAL);
  }

  function->data.function.ret_type = result_type;
  symbol->data_type = result_type;
}

// Zjistí, zda příkaz zaručeně ukončí funkci příkazem return
static bool semantic_always_returns(AstNode_t *node) {
  if (node == NULL) {
    return false;
  }

  switch (node->kind) {
  case AST_RETURN:
    return true;

  case AST_BLOCK: {
    AstNodeList_t *current = node->data.block.statements;

    while (current != NULL) {
      if (semantic_always_returns(current->node)) {
        return true;
      }

      current = current->next;
    }

    return false;
  }

  case AST_IF:
    return semantic_always_returns(node->data.if_stmt.then_block) &&
           semantic_always_returns(node->data.if_stmt.else_block);

  default:
    return false;
  }
}

// Ověří zda má již zkontrolovaná větev výsledek Unit
static bool semantic_has_unit_result(AstNode_t *node) {
  if (node == NULL) {
    return true;
  }

  if (node->kind == AST_IF) {
    return semantic_has_unit_result(node->data.if_stmt.then_block) &&
           semantic_has_unit_result(node->data.if_stmt.else_block);
  }

  if (node->kind == AST_BLOCK) {
    AstNodeList_t *last = NULL;
    DataType_t result_type = semantic_block_result(node, &last);

    if (result_type != DT_UNKNOWN) {
      return result_type == DT_UNIT;
    }
    // Větev může končit dalším if
    if (last && last->node->kind == AST_IF) {
      return semantic_has_unit_result(last->node);
    }

    return false;
  }

  return node->type == DT_UNIT;
}

// Najde pomocný záznam podle uzlu funkce v AST
static SemanticFunctionState_t *
semantic_find_function_state(AstNode_t *function) {
  SemanticFunctionState_t *current = semantic_function_states;

  while (current) {
    if (current->function == function) {
      return current;
    }

    current = current->next;
  }

  error_exit(function->y, function->x, "function state is missing",
             ERR_INTERNAL);
  return NULL;
}

static void semantic_check_recursive_cycle(SemanticFunctionState_t *target) {
  SemanticFunctionState_t *current = semantic_active_function;

  while (current != NULL) {
    if (!current->has_explicit_return_type) {
      error_exit(current->function->y, current->function->x,
                 "recursive function requires an explicit return type",
                 ERR_SEM_TYPE);
    }

    // Dosáhli jsme funkce, ke které se volání vrací.
    if (current == target) {
      return;
    }

    current = current->caller;
  }

  error_exit(-1, -1, "recursive function is missing from active chain",
             ERR_INTERNAL);
}

// Zkontroluje parametry a tělo jedné funkce
void semantic_check_function(AstNode_t *node, ScopeStack_t *scopes,
                             ScopeStack_t *global_func_table) {
  if (node == NULL || scopes == NULL || global_func_table == NULL) {
    error_exit(-1, -1, "function or scope stack is missing", ERR_INTERNAL);
  }

  if (node->kind != AST_FUNCTION) {
    error_exit(node->y, node->x, "expected function node", ERR_INTERNAL);
  }
  SemanticFunctionState_t *state = semantic_find_function_state(node);

  // Již zkontrolovanou funkci nemusíme kontrolovat znovu
  if (state->status == SEM_FUNCTION_CHECKED) {
    return;
  }

  if (state->status == SEM_FUNCTION_CHECKING) {
    semantic_check_recursive_cycle(state);
    return;
  }
  AstNode_t *body = node->data.function.body_block;
  if (!body) {
    error_exit(node->y, node->x, "function body is missing", ERR_INTERNAL);
  }

  // Jednovýrazové tělo sjednotíme na blok pro generátor
  if (body->kind != AST_BLOCK) {
    AstNode_t *block = ast_new_node(AST_BLOCK, body->x, body->y);

    ast_list_append(&block->data.block.statements, body);
    node->data.function.body_block = block;
    body = block;
  }

  state->caller = semantic_active_function;
  semantic_active_function = state;
  state->status = SEM_FUNCTION_CHECKING;
  scopestack_push(scopes);
  semantic_register_parameters(node->data.function.params, scopes);

  semantic_check_statements(body->data.block.statements, scopes,
                            global_func_table, node->data.function.ret_type);

  // Pokud všechny cesty končí příkazem return implicitní výsledek už neřešíme
  if (!semantic_always_returns(body)) {
    AstNodeList_t *last = NULL;
    DataType_t result_type = semantic_block_result(body, &last);
    DataType_t target = node->data.function.ret_type;

    if (last != NULL && last->node->kind == AST_IF) {
      if (target == DT_UNKNOWN) {
        if (!semantic_has_unit_result(last->node))
          error_exit(last->node->y, last->node->x,
                     "final if requires Unit results in all branches",
                     ERR_SEM_TYPE);
        result_type = DT_UNIT;
      } else if (target != DT_UNIT)
        error_exit(last->node->y, last->node->x,
                   "final if requires returns in all branches", ERR_SEM_TYPE);
    }

    if (result_type == DT_UNKNOWN && target != DT_UNIT) {
      error_exit(node->y, node->x, "cannot determine function result type",
                 ERR_SEM_TYPE);
    }

    if (target == DT_UNKNOWN) // result_type je zde známý
    {
      semantic_set_return_type(node, result_type, global_func_table);
      target = result_type;
    }

    if (target != DT_UNIT) // explicitní Unit zahodí hodnotu
    {
      if (!semantic_can_assign(target, result_type))
        error_exit(node->y, node->x, "incompatible function result type",
                   ERR_SEM_TYPE);
      if (target == DT_DOUBLE && result_type == DT_INT)
        last->node = semantic_int_to_double(last->node);
    }
  }

  scopestack_pop(scopes);
  state->status = SEM_FUNCTION_CHECKED;
  semantic_active_function = state->caller;
}