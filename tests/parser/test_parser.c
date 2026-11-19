#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "parser.h"
#include "ast.h"
#include "token.h"
#include "memory.h"

// Token queue for mocking lexer
#define MAX_TOKENS 100
static Token_t token_queue[MAX_TOKENS];
static int token_count = 0;
static int current_token_idx = 0;

void add_mock_token(TokenType_t type, const char* str) {
    if (token_count >= MAX_TOKENS) return;
    
    token_queue[token_count].type = type;
    token_queue[token_count].pos_x = 1;
    token_queue[token_count].pos_y = token_count + 1;
    
    if (str) {
        // Alokace přesné velikosti řetězce + 1 bajt pro ukončovací znak '\0'
        token_queue[token_count].token_string = (char*)mem_alloc(strlen(str) + 1);
        strcpy(token_queue[token_count].token_string, str);
    } else {
        // Alokace pro prázdný řetězec
        token_queue[token_count].token_string = (char*)mem_alloc(1);
        token_queue[token_count].token_string[0] = '\0';
    }
    
    token_count++;
}

// Mock lexer functions
int get_token(Token_t *token) {
    if (current_token_idx < token_count) {
        *token = token_queue[current_token_idx++];
    } else {
        token->type = T_EOF;
        token->token_string[0] = '\0';
    }

    return 0;
}

int peek_token(Token_t *token) {
    if (current_token_idx < token_count) {
        *token = token_queue[current_token_idx];
    } else {
        token->type = T_EOF;
        token->token_string[0] = '\0';
    }

    return 0;
}

void reset_mocks() {
    token_count = 0;
    current_token_idx = 0;
}

void print_test_name(const char* name) {
    printf("--- Running test: %s ---\n", name);
}

/**
 * 
 * AI vygenerovany kontent nize, na generaci generickych testu
 * AI model: gemini pro
 * 
 * Prompt: "Pomocí předchozích mock funkcí mi napiš unit testy pro parser v C. 
 * Potřebuji samostatné test cases pro tyto scénáře: if-else blok, while cyklus, deklarace uživatelské funkce, definice @main funkce, 
 * explicitní návrat přes 'return' a implicitní návrat pomocí standalone výrazu. 
 * Ke každému testu doplň resetování mocku a assert/ověření výsledku z parseru."
 * 
 */

void test_basic_program() {
    print_test_name("Basic Program (import + main function)");
    reset_mocks();
    
    // import ifj26.*
    add_mock_token(T_IMPORT, "import");
    add_mock_token(T_STRLIT, "ifj26");
    add_mock_token(T_DOT, "import");
    add_mock_token(T_MUL, "import");
    add_mock_token(T_EOL, NULL);
    
    // @main def main(): Unit = \n
    add_mock_token(T_MAIN, "@main");
    add_mock_token(T_DEF, "def");
    add_mock_token(T_ID, "main");
    add_mock_token(T_LPAR, "(");
    add_mock_token(T_RPAR, ")");
    add_mock_token(T_COL, ":");
    add_mock_token(T_UNIT, "Unit");
    add_mock_token(T_ASS, "=");
    add_mock_token(T_EOL, NULL);
    add_mock_token(T_INDENT, NULL);
    
    // val x = 5 \n
    add_mock_token(T_VAL, "val");
    add_mock_token(T_ID, "x");
    add_mock_token(T_ASS, "=");
    add_mock_token(T_INTLIT, "5"); // expression consumes this
    add_mock_token(T_EOL, NULL);
    
    add_mock_token(T_DEDENT, NULL);
    add_mock_token(T_EOF, NULL);

    AstNode_t* ast = parse_program();
    if (ast && ast->kind == AST_PROGRAM) {
        printf("PASSED: AST root created successfully.\n");
    } else {
        printf("FAILED: AST root missing or incorrect.\n");
    }
}

void test_function_params() {
    print_test_name("Function with parameters");
    reset_mocks();
    
    add_mock_token(T_IMPORT, "import");
    add_mock_token(T_STRLIT, "ifj26");
    add_mock_token(T_DOT, "import");
    add_mock_token(T_MUL, "import");
    add_mock_token(T_EOL, NULL);
    
    // def foo(a: Int, b: String) = \n
    add_mock_token(T_DEF, "def");
    add_mock_token(T_ID, "foo");
    add_mock_token(T_LPAR, "(");
    
    add_mock_token(T_ID, "a");
    add_mock_token(T_COL, ":");
    add_mock_token(T_INT, "Int");
    add_mock_token(T_COMMA, ",");
    
    add_mock_token(T_ID, "b");
    add_mock_token(T_COL, ":");
    add_mock_token(T_STRING, "String");
    
    add_mock_token(T_RPAR, ")");
    add_mock_token(T_ASS, "=");
    
    // single line body: a + 1
    add_mock_token(T_ID, "a"); // Expression consumes
    add_mock_token(T_EOL, NULL);
    
    add_mock_token(T_EOF, NULL);
    
    AstNode_t* ast = parse_program();
    if (ast && ast->data.program.funcs) {
        printf("PASSED: Parsed function with parameters.\n");
    } else {
        printf("FAILED: Could not parse function with parameters.\n");
    }
}

void test_if_condition() {
    print_test_name("If Condition");
    reset_mocks();
    
    // import ifj26.* \n
    add_mock_token(T_IMPORT, "import");
    add_mock_token(T_STRLIT, "ifj26");
    add_mock_token(T_DOT, "import");
    add_mock_token(T_MUL, "import");
    add_mock_token(T_EOL, NULL);
    
    // @main def main(): Unit = \n
    add_mock_token(T_MAIN, "@main");
    add_mock_token(T_DEF, "def");
    add_mock_token(T_ID, "main");
    add_mock_token(T_LPAR, "(");
    add_mock_token(T_RPAR, ")");
    add_mock_token(T_COL, ":");
    add_mock_token(T_UNIT, "Unit");
    add_mock_token(T_ASS, "=");
    add_mock_token(T_EOL, NULL);
    add_mock_token(T_INDENT, NULL);
    
    // if x then \n
    add_mock_token(T_IF, "if");
    add_mock_token(T_ID, "x");      // mock expr zkonzumuje 'x'
    add_mock_token(T_THEN, "then"); // mock expr se zastaví tady
    add_mock_token(T_EOL, NULL);
    add_mock_token(T_INDENT, NULL);
    
    // x = 1 \n
    add_mock_token(T_ID, "x");
    add_mock_token(T_ASS, "=");
    add_mock_token(T_INTLIT, "1");
    add_mock_token(T_EOL, NULL);
    add_mock_token(T_DEDENT, NULL);
    
    // else \n
    add_mock_token(T_ELSE, "else");
    add_mock_token(T_EOL, NULL);
    add_mock_token(T_INDENT, NULL);
    
    // x = 2 \n
    add_mock_token(T_ID, "x");
    add_mock_token(T_ASS, "=");
    add_mock_token(T_INTLIT, "2");
    add_mock_token(T_EOL, NULL);
    add_mock_token(T_DEDENT, NULL);
    
    add_mock_token(T_DEDENT, NULL); // Konec funkce main
    add_mock_token(T_EOF, NULL);

    AstNode_t* ast = parse_program();
    if (ast) printf("PASSED: Parsed IF condition.\n");
    else printf("FAILED: IF condition parsing failed.\n");
}

void test_while_loop() {
    print_test_name("While Loop");
    reset_mocks();
    
    add_mock_token(T_IMPORT, "import");
    add_mock_token(T_STRLIT, "ifj26");
    add_mock_token(T_DOT, "import");
    add_mock_token(T_MUL, "import");
    add_mock_token(T_EOL, NULL);
    
    // def loop(): Unit = \n
    add_mock_token(T_DEF, "def");
    add_mock_token(T_ID, "loop");
    add_mock_token(T_LPAR, "(");
    add_mock_token(T_RPAR, ")");
    add_mock_token(T_COL, ":");
    add_mock_token(T_UNIT, "Unit");
    add_mock_token(T_ASS, "=");
    add_mock_token(T_EOL, NULL);
    add_mock_token(T_INDENT, NULL);
    
    // while x do \n
    add_mock_token(T_WHILE, "while");
    add_mock_token(T_ID, "x");      // mock expr konzumuje
    add_mock_token(T_DO, "do");     // mock expr zastaví tady
    add_mock_token(T_EOL, NULL);
    add_mock_token(T_INDENT, NULL);
    
    // x = 1 \n
    add_mock_token(T_ID, "x");
    add_mock_token(T_ASS, "=");
    add_mock_token(T_INTLIT, "1");
    add_mock_token(T_EOL, NULL);
    
    add_mock_token(T_DEDENT, NULL); // konec bloku while
    add_mock_token(T_DEDENT, NULL); // konec bloku funkce loop
    add_mock_token(T_EOF, NULL);

    AstNode_t* ast = parse_program();
    if (ast) printf("PASSED: Parsed WHILE loop.\n");
    else printf("FAILED: WHILE loop parsing failed.\n");
}

void test_function_definition_and_main() {
    print_test_name("Function Definition & Main");
    reset_mocks();
    
    add_mock_token(T_IMPORT, "import");
    add_mock_token(T_STRLIT, "ifj26");
    add_mock_token(T_DOT, "import");
    add_mock_token(T_MUL, "import");
    add_mock_token(T_EOL, NULL);
    
    // def myFunc(a: Int): Int = \n
    add_mock_token(T_DEF, "def");
    add_mock_token(T_ID, "myFunc");
    add_mock_token(T_LPAR, "(");
    add_mock_token(T_ID, "a");
    add_mock_token(T_COL, ":");
    add_mock_token(T_INT, "Int");
    add_mock_token(T_RPAR, ")");
    add_mock_token(T_COL, ":");
    add_mock_token(T_INT, "Int");
    add_mock_token(T_ASS, "=");
    add_mock_token(T_EOL, NULL);
    add_mock_token(T_INDENT, NULL);
    
    // val b = a \n
    add_mock_token(T_VAL, "val");
    add_mock_token(T_ID, "b");
    add_mock_token(T_ASS, "=");
    add_mock_token(T_ID, "a");
    add_mock_token(T_EOL, NULL);
    add_mock_token(T_DEDENT, NULL); // Konec myFunc
    
    // @main def start(): Unit = \n
    add_mock_token(T_MAIN, "@main");
    add_mock_token(T_DEF, "def");
    add_mock_token(T_ID, "start");
    add_mock_token(T_LPAR, "(");
    add_mock_token(T_RPAR, ")");
    add_mock_token(T_COL, ":");
    add_mock_token(T_UNIT, "Unit");
    add_mock_token(T_ASS, "=");
    add_mock_token(T_EOL, NULL);
    add_mock_token(T_INDENT, NULL);
    
    // myFunc(5) \n
    add_mock_token(T_ID, "myFunc");
    add_mock_token(T_LPAR, "(");
    add_mock_token(T_INTLIT, "5");
    add_mock_token(T_RPAR, ")");
    add_mock_token(T_EOL, NULL);
    
    add_mock_token(T_DEDENT, NULL); // Konec start
    add_mock_token(T_EOF, NULL);

    AstNode_t* ast = parse_program();
    if (ast) printf("PASSED: Parsed normal and @main function.\n");
    else printf("FAILED: Function parsing failed.\n");
}

void test_explicit_return() {
    print_test_name("Explicit Return Keyword");
    reset_mocks();
    
    add_mock_token(T_IMPORT, "import");
    add_mock_token(T_STRLIT, "ifj26");
    add_mock_token(T_DOT, "import");
    add_mock_token(T_MUL, "import");
    add_mock_token(T_EOL, NULL);
    
    // def getNum(): Int = \n
    add_mock_token(T_DEF, "def");
    add_mock_token(T_ID, "getNum");
    add_mock_token(T_LPAR, "(");
    add_mock_token(T_RPAR, ")");
    add_mock_token(T_COL, ":");
    add_mock_token(T_INT, "Int");
    add_mock_token(T_ASS, "=");
    add_mock_token(T_EOL, NULL);
    add_mock_token(T_INDENT, NULL);
    
    // return 42 \n
    add_mock_token(T_RETURN, "return");
    add_mock_token(T_INTLIT, "42");
    add_mock_token(T_EOL, NULL);
    
    add_mock_token(T_DEDENT, NULL);
    add_mock_token(T_EOF, NULL);

    AstNode_t* ast = parse_program();
    if (ast) printf("PASSED: Parsed explicit 'return'.\n");
    else printf("FAILED: Explicit 'return' parsing failed.\n");
}

void test_standalone_return() {
    print_test_name("Standalone Value Return (Implicit)");
    reset_mocks();
    
    add_mock_token(T_IMPORT, "import");
    add_mock_token(T_STRLIT, "ifj26");
    add_mock_token(T_DOT, "import");
    add_mock_token(T_MUL, "import");
    add_mock_token(T_EOL, NULL);
    
    // def getString(): String = \n
    add_mock_token(T_DEF, "def");
    add_mock_token(T_ID, "getString");
    add_mock_token(T_LPAR, "(");
    add_mock_token(T_RPAR, ")");
    add_mock_token(T_COL, ":");
    add_mock_token(T_STRING, "String");
    add_mock_token(T_ASS, "=");
    add_mock_token(T_EOL, NULL);
    add_mock_token(T_INDENT, NULL);
    
    // "hello" \n  (Standalone expression tvořící návratovou hodnotu)
    add_mock_token(T_STRLIT, "hello"); 
    add_mock_token(T_EOL, NULL);
    
    add_mock_token(T_DEDENT, NULL);
    add_mock_token(T_EOF, NULL);

    AstNode_t* ast = parse_program();
    if (ast) printf("PASSED: Parsed standalone return value.\n");
    else printf("FAILED: Standalone return parsing failed.\n");
}

int main() {
    test_basic_program();
    test_function_params();
    test_if_condition();
    test_while_loop();
    test_function_definition_and_main();
    test_explicit_return();
    test_standalone_return();
    printf("All tests completed.\n");
    return 0;
}