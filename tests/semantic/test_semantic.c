/*
 * File: test_semantic.c
 * Description: Jednoduché testy sémantiky pomocí ručně sestaveného AST.
 *
 * AI-generated test scaffolding (ChatGPT, OpenAI).
 * Prompt: "Udělej mi test pro semantic AST sestav ručně, ať nepotřebuju hotový lexer a parser.
 *          Řiď se zadáním IFJ26. Otestuj pomocné funkcena typy a potom správný
 *          program s deklarací, přiřazením, voláním funkce a převodem Int na Double.
 *          Zkontroluj taky, co sémantika doplnila do AST. Přidej chybové případy vybírané argumentem:
 *          nedefinovaná proměnná a funkce, redefinice, přepis val, špatné typy,
 *          argumenty, return, rekurze bez návratového typu a chyby @main.
 *          Produkční kód neměň a používej skutečnou tabulku symbolů.
 *          Přidej krátký bash skript, který testy sestaví, každý případ spustí
 *          zvlášť a porovná přesný návratový kód. Vypiš selhání a celkové počty."
 * 
 * Dodatek k promptu: "Rozšiř mi ty stejné testy ještě o smíšené Int a Double,
 *          spojování řetězců, překrytí proměnné ve vnitřním bloku a použití
 *          proměnné mimo její rozsah. Ověř, že volaná funkce nevidí proměnné
 *          volajícího a že nejde přepisovat parametr. Přidej převod argumentu
 *          a návratové hodnoty z Int na Double, rekurzi s uvedeným typem,
 *          odvození Unit u main a chybnou podmínku if. U správných případů
 *          kontroluj i doplněné typy, konverze a interní názvy v AST."
 * 
 * Další dodatek: "Přidej do stejných souborů testy více parametrů různých
 *          typů a prohozeného pořadí argumentů. Otestuj vzájemnou
 *          rekurzi dvou funkcí s uvedenými návratovými typy i bez anotace
 *          některé funkce na cyklu. Přidej return v obou větvích if, špatný
 *          typ v jedné větvi a cestu bez kompatibilní návratové hodnoty.
 *          Ověř taky nedefinovanou proměnnou za return, protože se kontroluje
 *          i nedosažitelný kód. Doplň zbývající povinné vestavěné funkce podle
 *          sekce 4 specifikace a kontroluj jejich návratový typ a builtin_type
 *          v AST. Přidej chybný počet a typ argumentů, hlavně u subStr a ord.
 *          Zachovej samostatné procesy, přesné chybové kódy a jednoduchý výpis.
 *          Produkční kód neměň a nezaváděj další soubory."
 *
 *
 * Rozšíření testů pomocí ChatGPT (OpenAI), 25. 11. 2026.
 * Rozšiř existující test_semantic.c a run_semantic.sh pro povinnou sémantiku
 * IFJ26 bez BOOLTHEN a dalších rozšíření. Zachovej původní testy a ruční AST.
 * Přidej regresní případy nepovoleného použití Boolean, všechny kombinace
 * základních typů pro binární operátory, unární minus, práci s Unit, návratové
 * typy a cesty, while, rozsahy, parametry, volání dopředu a rekurzi.
 * Očekávané výsledky odvoď ze specifikace, ne z aktuální implementace.
 * U platných vstupů kontroluj také typy, konverze a vazby jmen doplněné do AST.
 * Použij skutečné AST, symtable, memory a error moduly; ne lexer, parser,
 * generátor ani náhrady modulů. Každý případ spusť v novém procesu s timeoutem,
 * kontroluj přesný exit kód, prázdný stdout a při chybě neprázdný stderr.
 * Produkční soubory neměň a nezkoušej běhové výsledky ani syntaxi.
 * Testovací sadu ověř také na pracovní kopii posledních zdrojů se dvěma
 * opravami Boolean popsanými v konverzaci; tuto kopii neodevzdávej.
 *
 * Usage:
 *   ./test_semantic types        # pomocné funkce; nepoužívá tabulku
 *   ./test_semantic              # správný program, očekávaný exit 0
 *   ./test_semantic <errcase>    # jeden chybný program
 *
 * errcase             očekávaný exit
 * undefined_var              3
 * undefined_func             3
 * duplicate_var              4
 * duplicate_func             4
 * immutable                  7
 * wrong_type                 6
 * wrong_args                 5
 * wrong_arg_type             5
 * wrong_return               6
 * return_without_type        6
 * recursive_without_type     6
 * main_missing               3
 * main_duplicate             4
 * main_params                5
 * main_type                  6
 *
 * Doplňující případy:
 * mixed_numeric              0
 * string_concat              0
 * shadowing                  0
 * out_of_scope               3
 * callee_scope               3
 * parameter_immutable        7
 * argument_conversion        0
 * return_conversion          0
 * recursive_explicit         0
 * wrong_condition            6
 * main_inferred_unit         0
 * narrowing                  6
 *
 * Nové skupiny (konkrétní jména a kódy také v run_semantic.sh):
 * parameters_order           0
 * parameters_swapped         5
 * mutual_explicit            0
 * mutual_missing_first       6
 * mutual_missing_second      6
 * branches_return            0
 * branches_wrong_return      6
 * branches_missing_result    6
 * unreachable_undefined      3
 * builtins                   0
 * builtin_*_count/type       5
 *
 * Selhání vlastní kontroly testu má exit 101, neznámý případ 102.
 * Neověřuje se výpočet hodnot ani běhový výstup generovaného programu.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "semantic.h"
#include "memory.h"

bool semantic_can_assign(DataType_t target, DataType_t source);
bool semantic_is_numeric(DataType_t type);
DataType_t semantic_minus_type(DataType_t operand);
DataType_t semantic_numeric_result(DataType_t left, DataType_t right);
DataType_t semantic_plus_type(DataType_t left, DataType_t right);
bool semantic_comparison(DataType_t left, DataType_t right);
bool semantic_equality(DataType_t left, DataType_t right);

#define CHECK(expr) do { if (!(expr)) { \
   fprintf(stderr, "FAIL na řádku %d: %s\n", __LINE__, #expr); \
   exit(101); } } while (0)

// Pomocné funkce pouze sestavují vstup. Výsledné typy doplní sémantika.
static AstNode_t *mk(AstNodeKind_t kind)
{
   AstNode_t *n = ast_new_node(kind, 1, 1);
   n->type = DT_UNKNOWN;
   return n;
}
static AstNode_t *lit_int(int value)
{
   AstNode_t *n = mk(AST_LIT_INT);
   n->data.literal.int_val = value;
   return n;
}
static AstNode_t *lit_str(const char *value)
{
   AstNode_t *n = mk(AST_LIT_STRING);
   n->data.literal.str_val = (char *)value;
   return n;
}
static AstNode_t *lit_double(double value)
{
   AstNode_t *n = mk(AST_LIT_DOUBLE);
   n->data.literal.double_val = value;
   return n;
}
static AstNode_t *binary(TokenType_t op, AstNode_t *left, AstNode_t *right)
{
   AstNode_t *n = mk(AST_BIN_OP);
   n->data.expr.op = op;
   n->data.expr.left = left;
   n->data.expr.right = right;
   return n;
}
static AstNode_t *var(const char *name)
{
   AstNode_t *n = mk(AST_VAR_REF);
   n->data.var_reference.name = (char *)name;
   return n;
}
static AstNode_t *decl(const char *name, DataType_t type, bool mutable, AstNode_t *value)
{
   AstNode_t *n = mk(AST_DECL);
   n->data.decl.name = (char *)name;
   n->data.decl.decl_type = type;
   n->data.decl.is_mutable = mutable;
   n->data.decl.init_expr = value;
   return n;
}
static AstNode_t *assign(const char *name, AstNode_t *value)
{
   AstNode_t *n = mk(AST_ASSIGN);
   n->data.assign.name = (char *)name;
   n->data.assign.value_expr = value;
   return n;
}
static AstNode_t *call(const char *name, AstNode_t *arg)
{
   AstNode_t *n = mk(AST_FUNC_CALL);
   n->data.func_call.func_name = (char *)name;
   n->data.func_call.builtin_type = BUILTIN_NONE;
   if (arg != NULL) ast_list_append(&n->data.func_call.args, arg);
   return n;
}
static AstNode_t *call_args(const char *name, AstNode_t *first,
                           AstNode_t *second, AstNode_t *third)
{
   AstNode_t *n = call(name, first);
   if (second != NULL) ast_list_append(&n->data.func_call.args, second);
   if (third != NULL) ast_list_append(&n->data.func_call.args, third);
   return n;
}
static void add(AstNode_t *body, AstNode_t *stmt)
{
   ast_list_append(&body->data.block.statements, stmt);
}
static AstNode_t *block(AstNode_t *stmt)
{
   AstNode_t *n = mk(AST_BLOCK);
   add(n, stmt);
   return n;
}
static AstNode_t *branch(AstNode_t *condition, AstNode_t *yes, AstNode_t *no)
{
   AstNode_t *n = mk(AST_IF);
   n->data.if_stmt.condition = condition;
   n->data.if_stmt.then_block = yes;
   n->data.if_stmt.else_block = no;
   return n;
}
static AstNode_t *function(const char *name, DataType_t type, AstNode_t *body)
{
   AstNode_t *n = mk(AST_FUNCTION);
   n->data.function.name = (char *)name;
   n->data.function.ret_type = type;
   n->data.function.body_block = body;
   return n;
}
static AstNode_t *parameter(const char *name, DataType_t type)
{
   AstNode_t *n = mk(AST_PARAM);
   n->data.param.name = (char *)name;
   n->data.param.param_type = type;
   return n;
}
static AstNode_t *ret(AstNode_t *value)
{
   AstNode_t *n = mk(AST_RETURN);
   n->data.ret_stmt.expr = value;
   return n;
}

// Vestavěné funkce se pouze kontrolují. Čtení vstupu ani výpis se neprovádí.
static bool test_builtins(const char *name, AstNode_t *prog, AstNode_t *body)
{
   if (!strcmp(name, "builtins")) {
      struct {
         AstNode_t *node;
         DataType_t result;
         Builtin_t builtin;
      } cases[] = {
         {call("print", mk(AST_LIT_UNIT)), DT_UNIT, BUILTIN_PRINT},
         {call("readLine", NULL), DT_STRING, BUILTIN_READLINE},
         {call("readInt", NULL), DT_INT, BUILTIN_READINT},
         {call("readDouble", NULL), DT_DOUBLE, BUILTIN_READDOUBLE},
         {call("toStr", lit_int(1)), DT_STRING, BUILTIN_TOSTR},
         {call("toInt", lit_double(1.5)), DT_INT, BUILTIN_TOINT},
         {call("strLength", lit_str("abc")), DT_INT, BUILTIN_STRLENGTH},
         {call_args("subStr", lit_str("abc"), lit_int(0), lit_int(2)), DT_STRING, BUILTIN_SUBSTR},
         {call_args("ord", lit_str("abc"), lit_int(0), NULL), DT_INT, BUILTIN_ORD},
         {call("chr", lit_int(65)), DT_STRING, BUILTIN_CHR}
      };
      size_t count = sizeof(cases) / sizeof(cases[0]);
      for (size_t i = 0; i < count; i++) add(body, cases[i].node);
      semantic_analyze(prog);
      for (size_t i = 0; i < count; i++) {
         CHECK(cases[i].node->type == cases[i].result);
         CHECK(cases[i].node->data.func_call.builtin_type == cases[i].builtin);
      }
      return true;
   }

   // Chybné počty u print už pokrývá původní wrong_args.
   AstNode_t *c = NULL;
   if (!strcmp(name, "builtin_readLine_count")) c = call("readLine", lit_str("x"));
   else if (!strcmp(name, "builtin_readInt_count")) c = call("readInt", lit_int(1));
   else if (!strcmp(name, "builtin_readDouble_count")) c = call("readDouble", lit_double(1));
   else if (!strcmp(name, "builtin_toStr_count")) c = call("toStr", NULL);
   else if (!strcmp(name, "builtin_toInt_count")) c = call("toInt", NULL);
   else if (!strcmp(name, "builtin_strLength_count")) c = call("strLength", NULL);
   else if (!strcmp(name, "builtin_subStr_count")) c = call_args("subStr", lit_str("abc"), lit_int(0), NULL);
   else if (!strcmp(name, "builtin_ord_count")) c = call("ord", lit_str("abc"));
   else if (!strcmp(name, "builtin_chr_count")) c = call("chr", NULL);
   else if (!strcmp(name, "builtin_toInt_type")) c = call("toInt", lit_str("x"));
   else if (!strcmp(name, "builtin_chr_type")) c = call("chr", lit_double(65));
   else if (!strcmp(name, "builtin_subStr_value_type")) c = call_args("subStr", lit_int(1), lit_int(0), lit_int(2));
   else if (!strcmp(name, "builtin_subStr_end_type")) c = call_args("subStr", lit_str("abc"), lit_int(0), lit_double(2));
   else if (!strcmp(name, "builtin_ord_value_type")) c = call_args("ord", lit_int(1), lit_int(0), NULL);
   else if (!strcmp(name, "builtin_ord_index_type")) c = call_args("ord", lit_str("abc"), lit_double(0), NULL);
   else return false;

   add(body, c);
   semantic_analyze(prog);
   return true;
}

// Pořadí parametrů, vzájemná rekurze a návratové cesty funkcí.
static bool test_functions(const char *name, AstNode_t *prog, AstNode_t *body)
{
   if (!strcmp(name, "parameters_order") || !strcmp(name, "parameters_swapped")) {
      AstNode_t *number = var("number");
      AstNode_t *text = var("text");
      AstNode_t *f_body = block(call("print", text));
      add(f_body, number);
      AstNode_t *f = function("f", DT_INT, f_body);
      AstNode_t *first = parameter("number", DT_INT);
      AstNode_t *second = parameter("text", DT_STRING);
      ast_list_append(&f->data.function.params, first);
      ast_list_append(&f->data.function.params, second);
      ast_list_append(&prog->data.program.funcs, f);
      bool swapped = !strcmp(name, "parameters_swapped");
      AstNode_t *c = swapped
         ? call_args("f", lit_str("text"), lit_int(1), NULL)
         : call_args("f", lit_int(1), lit_str("text"), NULL);
      add(body, c);
      semantic_analyze(prog);
      CHECK(number->type == DT_INT && text->type == DT_STRING);
      CHECK(c->type == DT_INT);
      CHECK(first->data.param.cg_name != NULL && second->data.param.cg_name != NULL);
      CHECK(number->data.var_reference.cg_name != NULL);
      CHECK(text->data.var_reference.cg_name != NULL);
      CHECK(!strcmp(first->data.param.cg_name, number->data.var_reference.cg_name));
      CHECK(!strcmp(second->data.param.cg_name, text->data.var_reference.cg_name));
      CHECK(strcmp(first->data.param.cg_name, second->data.param.cg_name) != 0);
      return true;
   }
   if (!strcmp(name, "mutual_explicit") || !strcmp(name, "mutual_missing_first") ||
       !strcmp(name, "mutual_missing_second")) {
      AstNode_t *a_call = call("b", NULL);
      AstNode_t *b_call = call("a", NULL);
      DataType_t a_type = !strcmp(name, "mutual_missing_first") ? DT_UNKNOWN : DT_INT;
      DataType_t b_type = !strcmp(name, "mutual_missing_second") ? DT_UNKNOWN : DT_INT;
      ast_list_append(&prog->data.program.funcs, function("a", a_type, a_call));
      ast_list_append(&prog->data.program.funcs, function("b", b_type, b_call));
      semantic_analyze(prog);
      CHECK(a_call->type == DT_INT && b_call->type == DT_INT);
      return true;
   }
   if (!strcmp(name, "branches_return") || !strcmp(name, "branches_wrong_return") ||
       !strcmp(name, "branches_missing_result")) {
      AstNode_t *yes = ret(lit_int(1));
      AstNode_t *no;
      if (!strcmp(name, "branches_wrong_return")) no = ret(lit_str("wrong"));
      else if (!strcmp(name, "branches_missing_result")) no = mk(AST_LIT_UNIT);
      else no = ret(lit_int(2));
      AstNode_t *f_body = block(branch(binary(T_LT, lit_int(1), lit_int(2)),
                                      block(yes), block(no)));
      ast_list_append(&prog->data.program.funcs, function("f", DT_INT, f_body));
      semantic_analyze(prog);
      CHECK(yes->data.ret_stmt.expr->type == DT_INT);
      CHECK(no->kind == AST_RETURN && no->data.ret_stmt.expr->type == DT_INT);
      return true;
   }
   if (!strcmp(name, "unreachable_undefined")) {
      AstNode_t *f_body = block(ret(lit_int(1)));
      add(f_body, call("print", var("missing")));
      ast_list_append(&prog->data.program.funcs, function("f", DT_INT, f_body));
      semantic_analyze(prog);
      return true;
   }
   return false;
}

// Několik přímých kontrol bez závislosti na fungování tabulky symbolů.
static void test_types(void)
{
   CHECK(semantic_can_assign(DT_INT, DT_INT));
   CHECK(semantic_can_assign(DT_DOUBLE, DT_INT));
   CHECK(!semantic_can_assign(DT_INT, DT_DOUBLE));
   CHECK(!semantic_can_assign(DT_INT, DT_STRING));
   CHECK(!semantic_can_assign(DT_UNKNOWN, DT_INT));
   CHECK(!semantic_can_assign(DT_INT, DT_UNKNOWN));
   CHECK(semantic_is_numeric(DT_INT));
   CHECK(semantic_is_numeric(DT_DOUBLE));
   CHECK(!semantic_is_numeric(DT_STRING));
   CHECK(!semantic_is_numeric(DT_UNIT));
   CHECK(semantic_minus_type(DT_INT) == DT_INT);
   CHECK(semantic_minus_type(DT_DOUBLE) == DT_DOUBLE);
   CHECK(semantic_numeric_result(DT_INT, DT_INT) == DT_INT);
   CHECK(semantic_numeric_result(DT_INT, DT_DOUBLE) == DT_DOUBLE);
   CHECK(semantic_numeric_result(DT_DOUBLE, DT_INT) == DT_DOUBLE);
   CHECK(semantic_numeric_result(DT_STRING, DT_INT) == DT_UNKNOWN);
   CHECK(semantic_plus_type(DT_STRING, DT_STRING) == DT_STRING);
   CHECK(semantic_plus_type(DT_STRING, DT_INT) == DT_UNKNOWN);
   CHECK(semantic_comparison(DT_STRING, DT_STRING));
   CHECK(semantic_comparison(DT_INT, DT_DOUBLE));
   CHECK(!semantic_comparison(DT_UNIT, DT_UNIT));
   CHECK(semantic_equality(DT_UNIT, DT_UNIT));
   CHECK(!semantic_equality(DT_BOOL, DT_BOOL));
   CHECK(!semantic_comparison(DT_BOOL, DT_BOOL));
   CHECK(semantic_numeric_result(DT_UNIT, DT_UNIT) == DT_UNKNOWN);
   CHECK(semantic_plus_type(DT_UNIT, DT_UNIT) == DT_UNKNOWN);
   CHECK(semantic_equality(DT_DOUBLE, DT_INT));
   CHECK(!semantic_equality(DT_STRING, DT_INT));
   CHECK(!semantic_equality(DT_UNKNOWN, DT_UNKNOWN));
}

// Doplňující případy. Úspěšné kontroly ověřují také změny provedené v AST.
static bool test_extra(const char *name, AstNode_t *prog,
                       AstNode_t *main_fn, AstNode_t *body)
{
   if (!strcmp(name, "mixed_numeric")) {
      AstNode_t *a = binary(T_ADD, lit_int(1), lit_double(2.5));
      AstNode_t *b = binary(T_MUL, lit_double(2.5), lit_int(2));
      add(body, a); add(body, b);
      semantic_analyze(prog);
      CHECK(a->type == DT_DOUBLE && b->type == DT_DOUBLE);
      CHECK(a->data.expr.left->kind == AST_INT2FLOAT);
      CHECK(b->data.expr.right->kind == AST_INT2FLOAT);
      CHECK(a->data.expr.left->data.conv.operand->type == DT_INT);
      CHECK(b->data.expr.right->data.conv.operand->type == DT_INT);
      return true;
   }
   if (!strcmp(name, "string_concat")) {
      AstNode_t *e = binary(T_ADD, lit_str("a"), lit_str("b"));
      add(body, decl("text", DT_UNKNOWN, false, e));
      semantic_analyze(prog);
      CHECK(e->type == DT_STRING);
      CHECK(e->data.expr.left->kind == AST_LIT_STRING);
      CHECK(e->data.expr.right->kind == AST_LIT_STRING);
      return true;
   }
   if (!strcmp(name, "shadowing")) {
      AstNode_t *outer = decl("x", DT_INT, false, lit_int(1));
      AstNode_t *inner = decl("x", DT_STRING, false, lit_str("inner"));
      AstNode_t *inside = var("x"), *outside = var("x");
      AstNode_t *yes = block(inner);
      add(yes, call("print", inside));
      add(body, outer);
      add(body, branch(binary(T_LT, lit_int(1), lit_int(2)), yes,
                       block(mk(AST_LIT_UNIT))));
      add(body, call("print", outside));
      semantic_analyze(prog);
      CHECK(inside->type == DT_STRING && outside->type == DT_INT);
      CHECK(outer->data.decl.cg_name != NULL && inner->data.decl.cg_name != NULL);
      CHECK(inside->data.var_reference.cg_name != NULL);
      CHECK(outside->data.var_reference.cg_name != NULL);
      CHECK(strcmp(outer->data.decl.cg_name, inner->data.decl.cg_name) != 0);
      CHECK(!strcmp(inside->data.var_reference.cg_name, inner->data.decl.cg_name));
      CHECK(!strcmp(outside->data.var_reference.cg_name, outer->data.decl.cg_name));
      return true;
   }
   if (!strcmp(name, "argument_conversion")) {
      AstNode_t *f = function("f", DT_DOUBLE, var("value"));
      ast_list_append(&f->data.function.params, parameter("value", DT_DOUBLE));
      ast_list_append(&prog->data.program.funcs, f);
      AstNode_t *original = lit_int(3);
      AstNode_t *c = call("f", original);
      add(body, c);
      semantic_analyze(prog);
      AstNode_t *converted = c->data.func_call.args->node;
      CHECK(c->type == DT_DOUBLE);
      CHECK(converted->kind == AST_INT2FLOAT && converted->type == DT_DOUBLE);
      CHECK(converted->data.conv.operand == original);
      return true;
   }
   if (!strcmp(name, "return_conversion")) {
      AstNode_t *original = lit_int(3);
      AstNode_t *r = mk(AST_RETURN);
      r->data.ret_stmt.expr = original;
      ast_list_append(&prog->data.program.funcs, function("f", DT_DOUBLE, block(r)));
      semantic_analyze(prog);
      CHECK(r->data.ret_stmt.expr->kind == AST_INT2FLOAT);
      CHECK(r->data.ret_stmt.expr->type == DT_DOUBLE);
      CHECK(r->data.ret_stmt.expr->data.conv.operand == original);
      return true;
   }
   if (!strcmp(name, "recursive_explicit")) {
      // Funkci pouze sémanticky kontrolujeme, její rekurzi nespouštíme.
      AstNode_t *c = call("f", NULL);
      ast_list_append(&prog->data.program.funcs, function("f", DT_INT, c));
      semantic_analyze(prog);
      CHECK(c->type == DT_INT);
      return true;
   }
   if (!strcmp(name, "main_inferred_unit")) {
      main_fn->data.function.ret_type = DT_UNKNOWN;
      semantic_analyze(prog);
      CHECK(main_fn->data.function.ret_type == DT_UNIT);
      return true;
   }

   if (!strcmp(name, "out_of_scope")) {
      add(body, branch(binary(T_LT, lit_int(1), lit_int(2)),
                       block(decl("x", DT_INT, false, lit_int(1))),
                       block(mk(AST_LIT_UNIT))));
      add(body, call("print", var("x")));
   } else if (!strcmp(name, "callee_scope")) {
      add(body, decl("x", DT_INT, false, lit_int(1)));
      add(body, call("f", NULL));
      ast_list_append(&prog->data.program.funcs,
                      function("f", DT_UNIT, block(call("print", var("x")))));
   } else if (!strcmp(name, "parameter_immutable")) {
      AstNode_t *f = function("f", DT_UNIT, block(assign("x", lit_int(2))));
      ast_list_append(&f->data.function.params, parameter("x", DT_INT));
      ast_list_append(&prog->data.program.funcs, f);
   } else if (!strcmp(name, "wrong_condition")) {
      add(body, branch(lit_int(1), block(mk(AST_LIT_UNIT)), block(mk(AST_LIT_UNIT))));
   } else if (!strcmp(name, "narrowing")) {
      add(body, decl("x", DT_INT, false, lit_double(1.5)));
   } else return false;

   semantic_analyze(prog);
   return true;
}

// Chybový případ upraví jinak platný program. Každý běží v novém procesu.
static bool build_error(const char *name, AstNode_t *prog,
                        AstNode_t *main_fn, AstNode_t *body)
{
   if (!strcmp(name, "undefined_var")) add(body, call("print", var("missing")));
   else if (!strcmp(name, "undefined_func")) add(body, call("missing", NULL));
   else if (!strcmp(name, "duplicate_var")) {
      add(body, decl("x", DT_INT, false, lit_int(1)));
      add(body, decl("x", DT_INT, false, lit_int(2)));
   } else if (!strcmp(name, "duplicate_func")) {
      ast_list_append(&prog->data.program.funcs,
                      function("start", DT_UNIT, mk(AST_LIT_UNIT)));
   } else if (!strcmp(name, "immutable")) {
      add(body, decl("x", DT_INT, false, lit_int(1)));
      add(body, assign("x", lit_int(2)));
   } else if (!strcmp(name, "wrong_type")) {
      add(body, decl("x", DT_INT, true, lit_int(1)));
      add(body, assign("x", lit_str("text")));
   } else if (!strcmp(name, "wrong_args")) add(body, call("print", NULL));
   else if (!strcmp(name, "wrong_arg_type")) add(body, call("strLength", lit_int(1)));
   else if (!strcmp(name, "wrong_return") || !strcmp(name, "return_without_type")) {
      AstNode_t *r = mk(AST_RETURN);
      r->data.ret_stmt.expr = lit_str("text");
      AstNode_t *f = function("f", !strcmp(name, "wrong_return") ? DT_INT : DT_UNKNOWN, r);
      AstNode_t *b = mk(AST_BLOCK);
      add(b, r);
      f->data.function.body_block = b;
      ast_list_append(&prog->data.program.funcs, f);
   } else if (!strcmp(name, "recursive_without_type")) {
      ast_list_append(&prog->data.program.funcs,
                      function("f", DT_UNKNOWN, call("f", NULL)));
   } else if (!strcmp(name, "main_missing")) main_fn->data.function.is_main = false;
   else if (!strcmp(name, "main_duplicate")) {
      AstNode_t *f = function("second", DT_UNIT, mk(AST_LIT_UNIT));
      f->data.function.is_main = true;
      ast_list_append(&prog->data.program.funcs, f);
   } else if (!strcmp(name, "main_params")) {
      ast_list_append(&main_fn->data.function.params, parameter("x", DT_INT));
   } else if (!strcmp(name, "main_type")) {
      main_fn->data.function.ret_type = DT_INT;
      add(body, lit_int(1));
   } else return false;
   return true;
}


// Další konstruktory platných uzlů AST; všechny typy odvozuje sémantika.
static AstNode_t *unit_value(void) { return mk(AST_LIT_UNIT); }
static AstNode_t *less(void) { return binary(T_LT, lit_int(1), lit_int(2)); }
static AstNode_t *while_node(AstNode_t *condition, AstNode_t *body)
{
   AstNode_t *n = mk(AST_WHILE);
   n->data.while_stmt.condition = condition;
   n->data.while_stmt.body_block = body;
   return n;
}
static AstNode_t *negative(AstNode_t *value)
{
   AstNode_t *n = mk(AST_UN_OP);
   n->data.expr.op = T_SUB;
   n->data.expr.right = value;
   return n;
}
static AstNode_t *typed_literal(int index)
{
   switch (index) {
   case 0: return lit_int(2);
   case 1: return lit_double(2.5);
   case 2: return lit_str("abc");
   case 3: return unit_value();
   default: exit(102);
   }
}

// Pevné tabulky očekávaných výsledků podle sekce 3 specifikace.
// Pořadí řádků a sloupců: Int, Double, String, Unit.
static void test_operator(int op_index, int left_index, int right_index)
{
   const TokenType_t ops[] = {T_ADD, T_SUB, T_MUL, T_DIV,
                              T_LT, T_LE, T_GT, T_GE, T_EQ, T_NEQ};
   const DataType_t arithmetic[4][4] = {
      {DT_INT, DT_DOUBLE, DT_UNKNOWN, DT_UNKNOWN},
      {DT_DOUBLE, DT_DOUBLE, DT_UNKNOWN, DT_UNKNOWN},
      {DT_UNKNOWN, DT_UNKNOWN, DT_UNKNOWN, DT_UNKNOWN},
      {DT_UNKNOWN, DT_UNKNOWN, DT_UNKNOWN, DT_UNKNOWN}
   };
   const DataType_t addition[4][4] = {
      {DT_INT, DT_DOUBLE, DT_UNKNOWN, DT_UNKNOWN},
      {DT_DOUBLE, DT_DOUBLE, DT_UNKNOWN, DT_UNKNOWN},
      {DT_UNKNOWN, DT_UNKNOWN, DT_STRING, DT_UNKNOWN},
      {DT_UNKNOWN, DT_UNKNOWN, DT_UNKNOWN, DT_UNKNOWN}
   };
   const DataType_t ordering[4][4] = {
      {DT_BOOL, DT_BOOL, DT_UNKNOWN, DT_UNKNOWN},
      {DT_BOOL, DT_BOOL, DT_UNKNOWN, DT_UNKNOWN},
      {DT_UNKNOWN, DT_UNKNOWN, DT_BOOL, DT_UNKNOWN},
      {DT_UNKNOWN, DT_UNKNOWN, DT_UNKNOWN, DT_UNKNOWN}
   };
   const DataType_t equality[4][4] = {
      {DT_BOOL, DT_BOOL, DT_UNKNOWN, DT_UNKNOWN},
      {DT_BOOL, DT_BOOL, DT_UNKNOWN, DT_UNKNOWN},
      {DT_UNKNOWN, DT_UNKNOWN, DT_BOOL, DT_UNKNOWN},
      {DT_UNKNOWN, DT_UNKNOWN, DT_UNKNOWN, DT_BOOL}
   };
   if (op_index < 0 || op_index > 9 || left_index < 0 || left_index > 3 ||
       right_index < 0 || right_index > 3) exit(102);
   DataType_t expected = op_index == 0 ? addition[left_index][right_index] :
      op_index < 4 ? arithmetic[left_index][right_index] :
      op_index < 8 ? ordering[left_index][right_index] :
                     equality[left_index][right_index];
   AstNode_t *left = typed_literal(left_index), *right = typed_literal(right_index);
   AstNode_t *e = binary(ops[op_index], left, right);
   AstNode_t *body = block(unit_value());
   AstNode_t *prog = mk(AST_PROGRAM);
   AstNode_t *main_fn = function("start", DT_UNIT, body);
   main_fn->data.function.is_main = true;
   ast_list_append(&prog->data.program.funcs, main_fn);
   if (op_index >= 4) add(body, branch(e, block(unit_value()), block(unit_value())));
   else add(body, decl("result", DT_UNKNOWN, false, e));
   semantic_analyze(prog);
   // Neplatná kombinace musí skončit chybou 6 ještě před tímto bodem.
   CHECK(expected != DT_UNKNOWN);
   CHECK(e->type == expected);
   if (left_index == 0 && right_index == 1) {
      CHECK(e->data.expr.left->kind == AST_INT2FLOAT);
      CHECK(e->data.expr.left->type == DT_DOUBLE);
      CHECK(e->data.expr.left->data.conv.operand == left);
      CHECK(e->data.expr.right == right);
   } else if (left_index == 1 && right_index == 0) {
      CHECK(e->data.expr.right->kind == AST_INT2FLOAT);
      CHECK(e->data.expr.right->type == DT_DOUBLE);
      CHECK(e->data.expr.right->data.conv.operand == right);
      CHECK(e->data.expr.left == left);
   } else {
      CHECK(e->data.expr.left == left && e->data.expr.right == right);
   }
}

// Další hranice povinné sémantiky; každý případ sestaví samostatný program.
static bool test_boundaries(const char *name, AstNode_t *prog,
                            AstNode_t *main_fn, AstNode_t *body)
{
   if (!strcmp(name, "boolean_standalone")) { // exit 6
      add(body, less());
      add(body, unit_value());
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "boolean_in_if_body")) { // exit 6
      AstNode_t *yes = block(less());
      add(yes, unit_value());
      add(body, branch(less(), yes, block(unit_value())));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "boolean_in_while_body")) { // exit 6
      AstNode_t *loop_body = block(less());
      add(loop_body, unit_value());
      add(body, while_node(less(), loop_body));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "boolean_nested_eq")) { // exit 6
      add(body, branch(binary(T_EQ, less(), less()), block(unit_value()), block(unit_value())));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "boolean_nested_neq")) { // exit 6
      add(body, branch(binary(T_NEQ, less(), less()), block(unit_value()), block(unit_value())));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "boolean_initializer")) { // exit 6
      add(body, decl("b", DT_UNKNOWN, false, less()));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "boolean_assignment")) { // exit 6
      add(body, decl("x", DT_INT, true, lit_int(1)));
      add(body, assign("x", less()));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "boolean_print")) { // exit 5
      add(body, call("print", less()));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "boolean_tostr")) { // exit 5
      add(body, call("toStr", less()));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "boolean_return")) { // exit 6
      ast_list_append(&prog->data.program.funcs, function("f", DT_UNIT, block(ret(less()))));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "boolean_inferred_return")) { // exit 6
      ast_list_append(&prog->data.program.funcs, function("f", DT_UNKNOWN, block(less())));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "boolean_conditions_valid")) { // exit 0
      AstNode_t *condition = less();
      add(body, branch(condition, block(unit_value()), block(unit_value())));
      AstNode_t *wc = binary(T_NEQ, unit_value(), unit_value());
      add(body, while_node(wc, block(unit_value())));
      semantic_analyze(prog);
      CHECK(condition->type == DT_BOOL && wc->type == DT_BOOL);
      return true;
   }
   if (!strcmp(name, "unary_int")) { // exit 0
      AstNode_t *original = lit_int(3);
      AstNode_t *e = negative(original);
      add(body, decl("n", DT_UNKNOWN, false, e));
      semantic_analyze(prog);
      CHECK(e->type == DT_INT);
      CHECK(e->data.expr.left == original && e->data.expr.right == NULL);
      return true;
   }
   if (!strcmp(name, "unary_double")) { // exit 0
      AstNode_t *original = lit_double(3.5);
      AstNode_t *e = negative(original);
      add(body, decl("n", DT_UNKNOWN, false, e));
      semantic_analyze(prog);
      CHECK(e->type == DT_DOUBLE);
      CHECK(e->data.expr.left == original && e->data.expr.right == NULL);
      return true;
   }
   if (!strcmp(name, "unary_unit")) { // exit 6
      add(body, negative(unit_value()));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "unary_bool")) { // exit 6
      add(body, negative(less()));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "unary_undefined")) { // exit 3
      add(body, negative(var("missing")));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "integer_division_type")) { // exit 0
      AstNode_t *e = binary(T_DIV, lit_int(7), lit_int(2));
      add(body, decl("result", DT_UNKNOWN, false, e));
      semantic_analyze(prog);
      CHECK(e->type == DT_INT);
      return true;
   }
   if (!strcmp(name, "division_by_zero_static")) { // exit 0
      AstNode_t *e = binary(T_DIV, lit_int(1), lit_int(0));
      add(body, decl("result", DT_UNKNOWN, false, e));
      semantic_analyze(prog);
      CHECK(e->type == DT_INT);
      return true;
   }
   if (!strcmp(name, "unit_variable_parameter")) { // exit 0
      AstNode_t *d = decl("u", DT_UNKNOWN, true, unit_value());
      add(body, d);
      add(body, assign("u", unit_value()));
      AstNode_t *f = function("f", DT_UNIT, block(var("value")));
      ast_list_append(&f->data.function.params, parameter("value", DT_UNIT));
      ast_list_append(&prog->data.program.funcs, f);
      AstNode_t *c = call("f", var("u"));
      add(body, c);
      semantic_analyze(prog);
      CHECK(d->data.decl.decl_type == DT_UNIT && c->type == DT_UNIT);
      CHECK(c->data.func_call.args->node->type == DT_UNIT);
      return true;
   }
   if (!strcmp(name, "unit_assign_number")) { // exit 6
      add(body, decl("u", DT_UNIT, true, unit_value()));
      add(body, assign("u", lit_int(1)));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "number_assign_unit")) { // exit 6
      add(body, decl("x", DT_INT, true, lit_int(1)));
      add(body, assign("x", unit_value()));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "unit_bare_return")) { // exit 0
      add(body, ret(NULL));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "int_bare_return")) { // exit 6
      ast_list_append(&prog->data.program.funcs, function("f", DT_INT, block(ret(NULL))));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "inferred_bare_return")) { // exit 6
      ast_list_append(&prog->data.program.funcs, function("f", DT_UNKNOWN, block(ret(NULL))));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "unit_discards_value")) { // exit 0
      AstNode_t *f = function("f", DT_UNIT, block(lit_int(9)));
      ast_list_append(&prog->data.program.funcs, f);
      AstNode_t *c = call("f", NULL);
      add(body, c);
      semantic_analyze(prog);
      CHECK(f->data.function.ret_type == DT_UNIT && c->type == DT_UNIT);
      return true;
   }
   if (!strcmp(name, "unit_discards_return")) { // exit 0
      AstNode_t *f = function("f", DT_UNIT, block(ret(lit_str("discard"))));
      ast_list_append(&prog->data.program.funcs, f);
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "unit_discards_undefined")) { // exit 3
      ast_list_append(&prog->data.program.funcs, function("f", DT_UNIT, block(ret(var("missing")))));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "infer_int")) { // exit 0
      AstNode_t *f = function("f", DT_UNKNOWN, lit_int(1));
      ast_list_append(&prog->data.program.funcs, f);
      AstNode_t *c = call("f", NULL);
      add(body, c);
      semantic_analyze(prog);
      CHECK(f->data.function.ret_type == DT_INT && c->type == DT_INT);
      return true;
   }
   if (!strcmp(name, "infer_double")) { // exit 0
      AstNode_t *f = function("f", DT_UNKNOWN, lit_double(1.5));
      ast_list_append(&prog->data.program.funcs, f);
      AstNode_t *c = call("f", NULL);
      add(body, c);
      semantic_analyze(prog);
      CHECK(f->data.function.ret_type == DT_DOUBLE && c->type == DT_DOUBLE);
      return true;
   }
   if (!strcmp(name, "infer_string")) { // exit 0
      AstNode_t *f = function("f", DT_UNKNOWN, lit_str("value"));
      ast_list_append(&prog->data.program.funcs, f);
      AstNode_t *c = call("f", NULL);
      add(body, c);
      semantic_analyze(prog);
      CHECK(f->data.function.ret_type == DT_STRING && c->type == DT_STRING);
      return true;
   }
   if (!strcmp(name, "infer_unit")) { // exit 0
      AstNode_t *f = function("f", DT_UNKNOWN, unit_value());
      ast_list_append(&prog->data.program.funcs, f);
      AstNode_t *c = call("f", NULL);
      add(body, c);
      semantic_analyze(prog);
      CHECK(f->data.function.ret_type == DT_UNIT && c->type == DT_UNIT);
      return true;
   }
   if (!strcmp(name, "implicit_return_conversion")) { // exit 0
      AstNode_t *original = lit_int(3);
      AstNode_t *f = function("f", DT_DOUBLE, original);
      ast_list_append(&prog->data.program.funcs, f);
      semantic_analyze(prog);
      AstNode_t *e = f->data.function.body_block->data.block.statements->node;
      CHECK(e->kind == AST_INT2FLOAT && e->type == DT_DOUBLE);
      CHECK(e->data.conv.operand == original);
      return true;
   }
   if (!strcmp(name, "infer_declaration_unit")) { // exit 0
      AstNode_t *f = function("f", DT_UNKNOWN, block(decl("x", DT_INT, false, lit_int(1))));
      ast_list_append(&prog->data.program.funcs, f);
      semantic_analyze(prog);
      CHECK(f->data.function.ret_type == DT_UNIT);
      return true;
   }
   if (!strcmp(name, "infer_assignment_unit")) { // exit 0
      AstNode_t *fb = block(decl("x", DT_INT, true, lit_int(1)));
      add(fb, assign("x", lit_int(2)));
      AstNode_t *f = function("f", DT_UNKNOWN, fb);
      ast_list_append(&prog->data.program.funcs, f);
      semantic_analyze(prog);
      CHECK(f->data.function.ret_type == DT_UNIT);
      return true;
   }
   if (!strcmp(name, "infer_while_unit")) { // exit 0
      AstNode_t *f = function("f", DT_UNKNOWN, block(while_node(less(), block(lit_int(9)))));
      ast_list_append(&prog->data.program.funcs, f);
      semantic_analyze(prog);
      CHECK(f->data.function.ret_type == DT_UNIT);
      return true;
   }
   if (!strcmp(name, "while_not_result")) { // exit 6
      ast_list_append(&prog->data.program.funcs, function("f", DT_INT, block(while_node(less(), block(lit_int(9))))));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "while_wrong_number")) { // exit 6
      add(body, while_node(lit_int(1), block(unit_value())));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "while_wrong_string")) { // exit 6
      add(body, while_node(lit_str("true"), block(unit_value())));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "while_wrong_unit")) { // exit 6
      add(body, while_node(unit_value(), block(unit_value())));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "while_return")) { // exit 0
      AstNode_t *fb = block(while_node(less(), block(ret(lit_int(7)))));
      add(fb, lit_int(0));
      ast_list_append(&prog->data.program.funcs, function("f", DT_INT, fb));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "while_return_wrong")) { // exit 6
      AstNode_t *fb = block(while_node(less(), block(ret(lit_str("wrong")))));
      add(fb, lit_int(0));
      ast_list_append(&prog->data.program.funcs, function("f", DT_INT, fb));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "while_return_needs_type")) { // exit 6
      AstNode_t *fb = block(while_node(less(), block(ret(unit_value()))));
      ast_list_append(&prog->data.program.funcs, function("f", DT_UNKNOWN, fb));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "nested_final_if_unit")) { // exit 0
      AstNode_t *inner = branch(less(), block(unit_value()), block(unit_value()));
      AstNode_t *outer = branch(less(), block(inner), block(unit_value()));
      AstNode_t *f = function("f", DT_UNKNOWN, block(outer));
      ast_list_append(&prog->data.program.funcs, f);
      semantic_analyze(prog);
      CHECK(f->data.function.ret_type == DT_UNIT);
      return true;
   }
   if (!strcmp(name, "nested_final_if_wrong")) { // exit 6
      AstNode_t *inner = branch(less(), block(lit_int(1)), block(unit_value()));
      AstNode_t *outer = branch(less(), block(inner), block(unit_value()));
      ast_list_append(&prog->data.program.funcs, function("f", DT_UNKNOWN, block(outer)));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "unit_final_if_values")) { // exit 0
      AstNode_t *last = branch(less(), block(lit_int(1)), block(lit_str("two")));
      ast_list_append(&prog->data.program.funcs, function("f", DT_UNIT, block(last)));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "early_return_with_fallback")) { // exit 0
      AstNode_t *fb = block(branch(less(), block(ret(lit_int(1))), block(unit_value())));
      add(fb, lit_int(2));
      ast_list_append(&prog->data.program.funcs, function("f", DT_INT, fb));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "early_return_wrong_fallback")) { // exit 6
      AstNode_t *fb = block(branch(less(), block(ret(lit_int(1))), block(unit_value())));
      add(fb, lit_str("wrong"));
      ast_list_append(&prog->data.program.funcs, function("f", DT_INT, fb));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "unreachable_wrong_return")) { // exit 6
      AstNode_t *fb = block(ret(lit_int(1)));
      add(fb, ret(lit_str("wrong")));
      ast_list_append(&prog->data.program.funcs, function("f", DT_INT, fb));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "unreachable_redefinition")) { // exit 4
      AstNode_t *fb = block(ret(lit_int(1)));
      add(fb, decl("x", DT_INT, false, lit_int(1)));
      add(fb, decl("x", DT_INT, false, lit_int(2)));
      ast_list_append(&prog->data.program.funcs, function("f", DT_INT, fb));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "use_before_declaration")) { // exit 3
      add(body, call("print", var("later")));
      add(body, decl("later", DT_INT, false, lit_int(1)));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "self_initializer")) { // exit 3
      add(body, decl("x", DT_UNKNOWN, false, var("x")));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "sibling_scope")) { // exit 3
      add(body, branch(less(), block(decl("x", DT_INT, false, lit_int(1))), block(call("print", var("x")))));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "separate_branch_names")) { // exit 0
      AstNode_t *a = decl("x", DT_INT, false, lit_int(1));
      AstNode_t *b = decl("x", DT_STRING, false, lit_str("x"));
      add(body, branch(less(), block(a), block(b)));
      semantic_analyze(prog);
      CHECK(a->data.decl.cg_name && b->data.decl.cg_name);
      CHECK(strcmp(a->data.decl.cg_name, b->data.decl.cg_name) != 0);
      return true;
   }
   if (!strcmp(name, "loop_scope")) { // exit 3
      add(body, while_node(less(), block(decl("x", DT_INT, false, lit_int(1)))));
      add(body, call("print", var("x")));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "loop_assignment_outer")) { // exit 0
      AstNode_t *d = decl("x", DT_INT, true, lit_int(1));
      AstNode_t *a = assign("x", lit_int(2));
      add(body, d);
      add(body, while_node(less(), block(a)));
      semantic_analyze(prog);
      CHECK(d->data.decl.cg_name && a->data.assign.cg_name);
      CHECK(!strcmp(d->data.decl.cg_name, a->data.assign.cg_name));
      return true;
   }
   if (!strcmp(name, "parameter_duplicate")) { // exit 4
      AstNode_t *f = function("f", DT_INT, var("x"));
      ast_list_append(&f->data.function.params, parameter("x", DT_INT));
      ast_list_append(&f->data.function.params, parameter("x", DT_INT));
      ast_list_append(&prog->data.program.funcs, f);
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "parameter_redefinition")) { // exit 4
      AstNode_t *f = function("f", DT_UNIT, block(decl("x", DT_INT, false, lit_int(1))));
      ast_list_append(&f->data.function.params, parameter("x", DT_INT));
      ast_list_append(&prog->data.program.funcs, f);
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "parameter_shadowing")) { // exit 0
      AstNode_t *p = parameter("x", DT_INT);
      AstNode_t *inner = decl("x", DT_STRING, false, lit_str("local"));
      AstNode_t *iv = var("x"), *ov = var("x");
      AstNode_t *yes = block(inner);
      add(yes, call("print", iv));
      AstNode_t *fb = block(branch(less(), yes, block(unit_value())));
      add(fb, ov);
      AstNode_t *f = function("f", DT_INT, fb);
      ast_list_append(&f->data.function.params, p);
      ast_list_append(&prog->data.program.funcs, f);
      semantic_analyze(prog);
      CHECK(iv->type == DT_STRING && ov->type == DT_INT);
      CHECK(iv->data.var_reference.cg_name && ov->data.var_reference.cg_name);
      CHECK(!strcmp(iv->data.var_reference.cg_name, inner->data.decl.cg_name));
      CHECK(!strcmp(ov->data.var_reference.cg_name, p->data.param.cg_name));
      CHECK(strcmp(p->data.param.cg_name, inner->data.decl.cg_name) != 0);
      return true;
   }
   if (!strcmp(name, "user_too_few")) { // exit 5
      AstNode_t *f = function("f", DT_INT, var("x"));
      ast_list_append(&f->data.function.params, parameter("x", DT_INT));
      ast_list_append(&prog->data.program.funcs, f);
      add(body, call("f", NULL));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "user_too_many")) { // exit 5
      ast_list_append(&prog->data.program.funcs, function("f", DT_INT, lit_int(1)));
      add(body, call("f", lit_int(1)));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "argument_narrowing")) { // exit 5
      AstNode_t *f = function("f", DT_INT, var("x"));
      ast_list_append(&f->data.function.params, parameter("x", DT_INT));
      ast_list_append(&prog->data.program.funcs, f);
      add(body, call("f", lit_double(1.5)));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "forward_inference_chain")) { // exit 0
      AstNode_t *fa = function("a", DT_UNKNOWN, call("b", NULL));
      AstNode_t *fb = function("b", DT_UNKNOWN, call("c", NULL));
      AstNode_t *fc = function("c", DT_UNKNOWN, lit_int(5));
      add(body, call("a", NULL));
      ast_list_append(&prog->data.program.funcs, fa);
      ast_list_append(&prog->data.program.funcs, fb);
      ast_list_append(&prog->data.program.funcs, fc);
      semantic_analyze(prog);
      CHECK(fa->data.function.ret_type == DT_INT && fb->data.function.ret_type == DT_INT && fc->data.function.ret_type == DT_INT);
      return true;
   }
   if (!strcmp(name, "recursion_three_missing")) { // exit 6
      ast_list_append(&prog->data.program.funcs, function("a", DT_INT, call("b", NULL)));
      ast_list_append(&prog->data.program.funcs, function("b", DT_INT, call("c", NULL)));
      ast_list_append(&prog->data.program.funcs, function("c", DT_UNKNOWN, call("a", NULL)));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "recursion_three_explicit")) { // exit 0
      ast_list_append(&prog->data.program.funcs, function("a", DT_INT, call("b", NULL)));
      ast_list_append(&prog->data.program.funcs, function("b", DT_INT, call("c", NULL)));
      ast_list_append(&prog->data.program.funcs, function("c", DT_INT, call("a", NULL)));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "main_inferred_nonunit")) { // exit 6
      main_fn->data.function.ret_type = DT_UNKNOWN;
      add(body, lit_int(1));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "main_custom_name")) { // exit 0
      main_fn->data.function.name = "runSomething";
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "builtin_toInt_widening")) { // exit 0
      AstNode_t *c = call("toInt", lit_int(3));
      add(body, c);
      semantic_analyze(prog);
      CHECK(c->type == DT_INT && c->data.func_call.builtin_type == BUILTIN_TOINT);
      CHECK(c->data.func_call.args->node->kind == AST_INT2FLOAT);
      CHECK(c->data.func_call.args->node->type == DT_DOUBLE);
      return true;
   }
   if (!strcmp(name, "builtin_subStr_start_type")) { // exit 5
      add(body, call_args("subStr", lit_str("abc"), lit_double(0), lit_int(1)));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "builtin_bounds_runtime")) { // exit 0
      AstNode_t *sub = call_args("subStr", lit_str("abc"), lit_int(-1), lit_int(99));
      AstNode_t *ord = call_args("ord", lit_str(""), lit_int(99), NULL);
      AstNode_t *chr = call("chr", lit_int(200));
      add(body, sub);
      add(body, ord);
      add(body, chr);
      semantic_analyze(prog);
      CHECK(sub->type == DT_STRING && ord->type == DT_INT && chr->type == DT_STRING);
      return true;
   }
   if (!strcmp(name, "builtin_any_values")) { // exit 0
      AstNode_t *c = call("toStr", unit_value());
      add(body, c);
      add(body, call("print", lit_str("abc")));
      add(body, call("print", lit_double(1.5)));
      semantic_analyze(prog);
      CHECK(c->type == DT_STRING && c->data.func_call.builtin_type == BUILTIN_TOSTR);
      return true;
   }
   if (!strcmp(name, "case_sensitive_variable")) { // exit 3
      add(body, decl("value", DT_INT, false, lit_int(1)));
      add(body, call("print", var("Value")));
      semantic_analyze(prog);
      return true;
   }
   if (!strcmp(name, "case_sensitive_function")) { // exit 3
      ast_list_append(&prog->data.program.funcs, function("f", DT_UNIT, unit_value()));
      add(body, call("F", NULL));
      semantic_analyze(prog);
      return true;
   }
   return false;
}

int main(int argc, char **argv)
{
   if (argc == 5 && !strcmp(argv[1], "operator")) {
      // Argumenty této větve vytváří run_semantic.sh, nejde o zdrojový IFJ26.
      test_operator(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]));
      mem_cleanup();
      return 0;
   }
   if (argc == 2 && !strcmp(argv[1], "types")) {
      test_types();
      mem_cleanup();
      return 0;
   }
   if (argc == 2 && !strcmp(argv[1], "minus_string")) {
      semantic_minus_type(DT_STRING); // očekává se exit 6
      return 101;
   }
   if (argc > 2) return 102;

   AstNode_t *prog = mk(AST_PROGRAM);
   AstNode_t *body = mk(AST_BLOCK);
   add(body, mk(AST_LIT_UNIT));
   AstNode_t *main_fn = function("start", DT_UNIT, body);
   main_fn->data.function.is_main = true;
   ast_list_append(&prog->data.program.funcs, main_fn);

   AstNode_t *d = NULL, *a = NULL, *r = NULL, *c = NULL, *f = NULL, *p = NULL;
   if (argc == 2) {
      if (test_boundaries(argv[1], prog, main_fn, body) ||
          test_functions(argv[1], prog, body) || test_builtins(argv[1], prog, body)) {
         mem_cleanup();
         return 0;
      }
      if (test_extra(argv[1], prog, main_fn, body)) {
         mem_cleanup();
         return 0;
      }
      if (!build_error(argv[1], prog, main_fn, body)) {
         fprintf(stderr, "Neznámý test: %s\n", argv[1]);
         mem_cleanup();
         return 102;
      }
   } else {
      // var x: Double = 1; x = 2; print(x)
      d = decl("x", DT_DOUBLE, true, lit_int(1));
      a = assign("x", lit_int(2));
      r = var("x");
      c = call("print", r);
      add(body, d); add(body, a); add(body, c);

      // def identity(value: Int) = value; identity(3)
      // Definice je v seznamu až za main: ověří se také volání dopředu.
      p = parameter("value", DT_INT);
      f = function("identity", DT_UNKNOWN, var("value"));
      ast_list_append(&f->data.function.params, p);
      ast_list_append(&prog->data.program.funcs, f);
      add(body, call("identity", lit_int(3)));
   }

   semantic_analyze(prog);

   if (argc == 1) {
      CHECK(d->data.decl.decl_type == DT_DOUBLE);
      CHECK(d->data.decl.init_expr->kind == AST_INT2FLOAT);
      CHECK(d->data.decl.init_expr->type == DT_DOUBLE);
      CHECK(a->data.assign.value_expr->kind == AST_INT2FLOAT);
      CHECK(r->type == DT_DOUBLE);
      CHECK(c->type == DT_UNIT);
      CHECK(c->data.func_call.builtin_type == BUILTIN_PRINT);
      CHECK(d->data.decl.cg_name != NULL);
      CHECK(a->data.assign.cg_name != NULL);
      CHECK(r->data.var_reference.cg_name != NULL);
      CHECK(!strcmp(d->data.decl.cg_name, a->data.assign.cg_name));
      CHECK(!strcmp(d->data.decl.cg_name, r->data.var_reference.cg_name));
      CHECK(f->data.function.ret_type == DT_INT);
      CHECK(f->data.function.body_block->kind == AST_BLOCK);
      CHECK(p->data.param.cg_name != NULL);
   }
   mem_cleanup();
   return 0;
}
