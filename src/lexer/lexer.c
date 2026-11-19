/**
 * 
 * File: lexer.c
 * Author: Adam Frýdek
 * Reviewer: Matyáš Vrňák
 * Date: 06.10.26
 * 
 * Description: 
 * 
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <ctype.h>
#include "lexer.h"
#include "token.h"
#include "memory.h"
#include "ifj_error.h"
#include "dynstring.h"

#define MAX_INDENT_DEPTH 512

#define NO_COMMENT 0
#define ONE_LINE_COMMENT 1
#define MULTI_LINE_COMMENT 2

typedef struct{
    char *cursor; // Cursor ukazuje na aktivni adresu v pameti (nacetli jsme si soubor do pameti)
    int pos_y; // souradnice kurzoru
    int pos_x;

    char *token_start; // Jak budeme stavet token tak to pujde od token_start po cursor
    int start_pos_y; // Souradnice zacatku tokenu
    int start_pos_x; 

    int indent_stack[MAX_INDENT_DEPTH]; // zasobnik odsazeni
    int indent_top;                     // index vrcholu zasobniku
    int pending_dedents;                // kolik T_DEDENT jeste musime vratit
    bool pending_indent;
    int logical_line_indent;
    bool first_token_on_line;  // Na zjisteni jestli je to prvni token na radku nebo ne

    int paren_depth; // pocet vnorenych zavorek

    int comment_depth; // pocet vnorenych komentaru

    bool multiline_comment; // pokud je komentar na vice radku tak za nim nic nesmi byt
} lexer_state_t;

static lexer_state_t lexer_state = {
    .cursor = NULL,
    .pos_y = 1,
    .pos_x = 0,
    .indent_stack = {0},
    .indent_top = 0,
    .pending_dedents = 0,
    .pending_indent = false,
    .logical_line_indent = 0,
    .first_token_on_line = true,
    .paren_depth = 0,
    .comment_depth = 0,
    .multiline_comment = false,
};


/*

typedef enum {
   T_DEF, T_DO, T_DOUBLE, T_ELSE, T_IF, T_IMPORT, T_INT, T_RETURN, 
   T_STRING, T_THEN, T_UNIT, T_VAL, T_VAR, T_WHILE, 
   T_BOOLEAN, T_CASE, T_CLASS, T_EXTENSION, T_FOR, T_LIST, T_MATCH, T_TYPE, 
   T_MAIN,
   T_ADD, T_SUB, T_MUL, T_DIV,
   T_LT, T_GT, T_LE, T_GE,
   T_EQ, T_NEQ,
   T_LPAR, T_RPAR, T_COL, T_COMMA,
   T_ASS,
   
   T_ID,
   T_INTLIT, T_DLIT, T_STRLIT, T_ULIT,
   T_EOL, T_EOF, T_INDENT, T_DEDENT, 
   T_IMPORT_STR
} TokenType_t;

*/

static char *token_keywords[] = {
    "def", "do", "Double", "else", "if", "import", "Int", "return",
    "String", "then", "Unit", "val", "var", "while",

    // rozsireni
    "Boolean", "case", "class", "extension", "for", "List", "match", "type", 

    // ostatni klicove slova tokenu, odpovidajici Token_t
    "@main",
    "+", "-", "*", "/",
    "<", ">", "<=", ">=",
    "==", "!=",
    "(", ")", ":", ",",
    "=", ".",
    
    NULL
};

// Charaktery znacici dalsi token, tak se rozlomi na vlastni token
static char op_chars[] = {
    ':', ',', '(', ')', '+', '-', '*', '/', '<', '>', '=', '!', //'"',
    '\0'
};

// Otevrene souboru pro lexikalni analyzu
static FILE* open_file(char *fname) {
    if (fname == NULL) { // TODO spis cist z stdin
        return stdin;
    }

    FILE *file = fopen(fname, "r");
    if (file == NULL) {
        error_exit(-1, -1, "could not open file", ERR_INTERNAL);
    }

    return file;
}

// Precteme cely soubor do pameti
static char *read_file(FILE *fp) {
    if (fp == NULL) {
        fp = stdin;
    }

    // TODO change from fseek in case they call it from stdin
    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    char *buffer = mem_alloc(file_size + 1);
    if (buffer == NULL) {
        error_exit(-1, -1, "memory allocation failed", ERR_INTERNAL);
    }

    size_t bytes_read = fread(buffer, 1, file_size, fp);
    buffer[bytes_read] = '\0';

    return buffer;
}


static void close_file(FILE *fp){
    fclose(fp);
}
// Pomocna funkce na nalezeni TokenType_t tokenu, mame spravne serazene token_keywords vuci TokenType_T
static TokenType_t find_token_type(char *str){
    for (int i = 0; token_keywords[i] != NULL; i++){
        if (strcmp(str, token_keywords[i]) == 0){
            return (TokenType_t)i;
        }
    }

    return T_ID;
    //error_exit(lexer_state.pos_y, lexer_state.pos_x, "invalid symbol", ERR_LEXICAL);
}

// Pomocna funkce na nahlednuti do dalsiho znaku
static char *peek_cursor(char *cursor) {
    return ++cursor;
}


// Pomocna funkce na pohyb kurzoru a upraveni souradnic
static char *move_cursor(char *cursor){
    if (*cursor == '\n') {
        lexer_state.pos_y++;
        lexer_state.pos_x = 0;
        lexer_state.first_token_on_line = true;
    } else {
        lexer_state.pos_x++;
    }

    return ++cursor;
}