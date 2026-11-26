/**
 * 
 * File: lexer.c
 * Author: Adam Frýdek
 * Reviewer: Matyáš Vrňák
 * Date: 06.10.26
 * 
 * Description: lexikální analyzátor, Načte celý zdrojový soubor do paměti a pomocí konečného automatu
 * z něj na požádání vytváří tokeny pro parser. Kromě identifikátorů, klíčových slov, operátorů a literálů
 * zpracovává i odsazení pomocí zásobníku a generuje tokeny T_INDENT a T_DEDENT. 
 * Přeskakuje bílé znaky a komentáře (včetně vnořených víceřádkových).
 * Rozhraní: lexer_init(), get_token(), peek_token().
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

    bool need_eol_before_eof; // Pokud skoncil soubor na konci tokenu, musime spustit jeste jeden EOL
} lexer_state_t;

static lexer_state_t lexer_state = {
    .cursor = NULL,
    .pos_y = 1,
    .pos_x = 1,
    .indent_stack = {0},
    .indent_top = 0,
    .pending_dedents = 0,
    .pending_indent = false,
    .logical_line_indent = 0,
    .first_token_on_line = true,
    .paren_depth = 0,
    .comment_depth = 0,
    .multiline_comment = false,
    .need_eol_before_eof = false,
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
    "&&", "||", "!",
    "true", "false",
    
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

    DynString buf = {0};
    dyn_init(&buf);

    int ch;
    while ((ch = fgetc(fp)) != EOF) {
        dyn_append(&buf, (char)ch);
    }

    char *buffer = mem_alloc(buf.str_len + 1);
    if (buffer == NULL) {
        dyn_free(&buf);
        error_exit(-1, -1, "memory allocation failed", ERR_INTERNAL);
    }

    if (buf.str_len > 0) {
        memcpy(buffer, buf.str, buf.str_len);
    }
    buffer[buf.str_len] = '\0';
    dyn_free(&buf);

    return buffer;
}

static void close_file(FILE *fp) {
    if (fp != NULL && fp != stdin) {
        fclose(fp);
    }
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
        lexer_state.pos_x = 1;
        lexer_state.first_token_on_line = true;
    } else {
        lexer_state.pos_x++;
    }

    return ++cursor;
}

// Pomocna funkce co preskoci vsechny znaky ktere se maji preskocit, popripade se vrati zpatky o jeden znak pokud je to potreba
static bool is_whitespace(char c) {
    if (lexer_state.first_token_on_line)
        return (c == ' ' || c == '\r' || c == '\n');

    if (lexer_state.paren_depth > 0)
        return (c == ' ' || c == '\t' || c == '\r' || c == '\n');

    return (c == ' ' || c == '\t' || c == '\r');
}

// Pomocna funkce na zjisteni komentaru, 0- neni, 1-jednoradkovy, 2-viceradkovy
static int is_comment(char *cursor){
    if (*cursor == '/' && *(cursor+1) == '/'){
        return ONE_LINE_COMMENT;
    }
    if (*cursor == '/' && *(cursor+1) == '*'){
        return MULTI_LINE_COMMENT;
    }
    return NO_COMMENT;
}

// Preskoceni vsech bilych znaku a komentaru pokud nasleduji za bilymi znaky
static char *clear_whitespaces(char *cursor){ // TODO predelat na FSM
    typedef enum{
        S_WHITE, S_ONE_COMMENT, S_MULTI_COMMENT
    } white_space_t;

    white_space_t state = S_WHITE;

    bool do_eol = false;
    int spaces = 0;
    while (1){
        if (*cursor == '\n'){
            spaces = 0; 
        }
        switch (state){
            case S_WHITE:{
                if (is_whitespace(*cursor)){
                    if (lexer_state.first_token_on_line && *cursor != '\n')
                        spaces++;
                    break;
                } else if (is_comment(cursor) == ONE_LINE_COMMENT){
                    spaces = 0;
                    state = S_ONE_COMMENT;
                } else if (is_comment(cursor) == MULTI_LINE_COMMENT){
                    cursor = move_cursor(cursor);
                    state = S_MULTI_COMMENT;
                } else if (lexer_state.first_token_on_line){
                    // Jestli jsme se zastavili na tabulatoru je to chyba
                    if (*cursor == '\t'){
                        error_exit(lexer_state.pos_y, lexer_state.pos_x, "tabulator can't be used as an indent", ERR_LEXICAL);
                    }

                    if (*cursor == '\0'){
                        spaces = 0;
                    }

                    // Pokud jsme v zavorkach, musime mit vic mezer na zacatku
                    if (lexer_state.paren_depth > 0) {
                        if (*cursor != '\0' && spaces <= lexer_state.logical_line_indent) {
                            error_exit(lexer_state.pos_y, lexer_state.pos_x,
                                    "not enough spaces, minimum is the indent of last logical line", ERR_LEXICAL);
                        }
                        lexer_state.first_token_on_line = false;
                        return cursor;
                    } else if (lexer_state.paren_depth == 0){
                        lexer_state.logical_line_indent = spaces;
                    }

                    lexer_state.first_token_on_line = false;

                    if (spaces > lexer_state.indent_stack[lexer_state.indent_top]){
                        lexer_state.indent_stack[++lexer_state.indent_top] = spaces;
                        lexer_state.pending_indent = true;
                        return cursor;
                    } else if (spaces < lexer_state.indent_stack[lexer_state.indent_top]){
                        while (1){
                            if (lexer_state.indent_stack[lexer_state.indent_top] == spaces){
                                return cursor;
                            }
                            if (lexer_state.indent_top == 0){
                                error_exit(lexer_state.pos_y, lexer_state.pos_x, "wrong identation", ERR_LEXICAL);
                            }
                            lexer_state.indent_top--;
                            lexer_state.pending_dedents++;
                        }
                    }

                    return cursor;
                }  else{
                    return cursor;
                }
            } break;
            case S_ONE_COMMENT:{
                if (*cursor != '\n' && *cursor != '\0'){
                    cursor = move_cursor(cursor);
                    continue;
                }else {
                    state = S_WHITE;
                    continue;
                }
            } break;
            case S_MULTI_COMMENT: {
                int depth = 1;

                while (depth > 0) {
                    if (*cursor == '\n'){
                        spaces = 0; 
                        lexer_state.multiline_comment = true;
                        if (!lexer_state.first_token_on_line){
                            do_eol = true;
                        }
                    }
                    if (*cursor == '\0') {
                        error_exit(lexer_state.pos_y, lexer_state.pos_x, "comment not ended", ERR_LEXICAL);
                    }

                    if (cursor[0] == '/' && cursor[1] == '*') {
                        depth++;
                        cursor = move_cursor(cursor); // preskocime oba dva znaky
                        cursor = move_cursor(cursor);
                    } else if (cursor[0] == '*' && cursor[1] == '/') {
                        depth--;
                        cursor = move_cursor(cursor);
                        cursor = move_cursor(cursor);
                    } else {
                        cursor = move_cursor(cursor);
                    }
                }

                if (lexer_state.multiline_comment) {
                    lexer_state.multiline_comment = false;
                    while (*cursor == ' ' || *cursor == '\t' || *cursor == '\r') {
                        cursor = move_cursor(cursor);
                    }
                    if (is_comment(cursor) == ONE_LINE_COMMENT) {
                        state = S_ONE_COMMENT;
                        continue;
                    } else if (*cursor != '\n' && *cursor != '\0') {
                        error_exit(lexer_state.pos_y, lexer_state.pos_x,
                                   "tokens are not allowed after multiline block comment", ERR_LEXICAL);
                    }
                }

                state = S_WHITE;
                if (do_eol)
                    lexer_state.first_token_on_line = false;
                continue;
            } break;
        }

        cursor = move_cursor(cursor);
    }

    return cursor;
}

// Pomocna funkce na poznani jestli je znak stop_char
static bool is_op_char(char c){
    for (int i = 0; op_chars[i] != '\0'; i++){
        if (c == op_chars[i]){
            return true;
        }
    }

    return false;
}

// Funkce na naplneni tokenu, pokud neni string nastavi se NULL
static void populate_token(Token_t* token, TokenType_t token_type, int pos_x, int pos_y){
    // Uvolnime posledni token_string, aby nam neplaval v pameti
    if (token->token_string != NULL){
        //mem_free(token->token_string);
        token->token_length = 0;
        token->token_string = NULL;
    }

    switch (token_type){
        case T_STRLIT:{
            int len = strlen(token->val.str_val);
            token->token_length = len;
        } break;
        case T_ID:{
            int len = lexer_state.cursor - lexer_state.token_start; // Odecteme od sebe adresy
            char *str = mem_alloc(len + 1);
            strncpy(str, lexer_state.token_start, len);
            str[len] = '\0';

            token->token_string = str;
            token->type = find_token_type(str);
            token->pos_x = pos_x;
            token->pos_y = pos_y;

            lexer_state.need_eol_before_eof = true; // odesel realny token, potrebujeme EOL
            return;
        } break;
        default:
            break;
    }

    token->type = token_type;
    token->pos_x = pos_x;
    token->pos_y = pos_y;

    if (token_type == T_EOL) {
        lexer_state.need_eol_before_eof = false;
    } else if (token_type != T_INDENT && token_type != T_DEDENT && token_type != T_EOF) {
        lexer_state.need_eol_before_eof = true;
    }
}


//    "&&", "||", "!",

// Funkce na urceni operatoru
static void scan_operator(Token_t* token){
    switch (*lexer_state.cursor){
        case '=': {
            char *next_cur = peek_cursor(lexer_state.cursor);
            if (*next_cur == '='){
                lexer_state.cursor = move_cursor(lexer_state.cursor);
                populate_token(token, T_EQ, lexer_state.start_pos_x, lexer_state.start_pos_y);
            } else {
                populate_token(token, T_ASS, lexer_state.start_pos_x, lexer_state.start_pos_y);
            }
        } return;
        case '<': {
            char *next_cur = peek_cursor(lexer_state.cursor);
            if (*next_cur == '='){
                lexer_state.cursor = move_cursor(lexer_state.cursor);
                populate_token(token, T_LE, lexer_state.start_pos_x, lexer_state.start_pos_y);
            } else {
                populate_token(token, T_LT, lexer_state.start_pos_x, lexer_state.start_pos_y);
            }
        } return;
        case '>': {
            char *next_cur = peek_cursor(lexer_state.cursor);
            if (*next_cur == '='){
                lexer_state.cursor = move_cursor(lexer_state.cursor);
                populate_token(token, T_GE, lexer_state.start_pos_x, lexer_state.start_pos_y);
            } else {
                populate_token(token, T_GT, lexer_state.start_pos_x, lexer_state.start_pos_y);
            }
        } return;
        case '!': {
            char *next_cur = peek_cursor(lexer_state.cursor);
            if (*next_cur == '='){
                lexer_state.cursor = move_cursor(lexer_state.cursor);
                populate_token(token, T_NEQ, lexer_state.start_pos_x, lexer_state.start_pos_y);
            } else {
                lexer_state.cursor = move_cursor(lexer_state.cursor);
                populate_token(token, T_NOT, lexer_state.start_pos_x, lexer_state.start_pos_y);
            }
        } break;
        case '&': {
            char *next_cur = peek_cursor(lexer_state.cursor);
            if (*next_cur == '&'){
                lexer_state.cursor = move_cursor(lexer_state.cursor);
                populate_token(token, T_AND, lexer_state.start_pos_x, lexer_state.start_pos_y);
            } else {
                error_exit(lexer_state.pos_y, lexer_state.pos_x, "'&' is an invalid symbol", ERR_LEXICAL);
            }
        } break;
        case '|': {
            char *next_cur = peek_cursor(lexer_state.cursor);
            if (*next_cur == '|'){
                lexer_state.cursor = move_cursor(lexer_state.cursor);
                populate_token(token, T_OR, lexer_state.start_pos_x, lexer_state.start_pos_y);
            } else {
                error_exit(lexer_state.pos_y, lexer_state.pos_x, "'|' is an invalid symbol", ERR_LEXICAL);
            }
        } break;
        case '(':{
            lexer_state.paren_depth++;

            populate_token(token, T_LPAR, lexer_state.start_pos_x, lexer_state.start_pos_y);
            return;
        }
        case ')':{
            if (lexer_state.paren_depth > 0) {
                lexer_state.paren_depth--;
            }

            populate_token(token, T_RPAR, lexer_state.start_pos_x, lexer_state.start_pos_y);
            return;
        }
        default: {
            // Toto je celkem hnusny hack, ale nenapadlo me jak jinak to vyresit
            char next_char_temp = *(lexer_state.cursor + 1); // Ulozime si obsah 
            *(lexer_state.cursor+1) = '\0';

            populate_token(token, find_token_type(lexer_state.cursor), lexer_state.start_pos_x, lexer_state.start_pos_y);

            *(lexer_state.cursor+1) = next_char_temp;
            return;
        }
    }
}

// Pomocna funkce na postaveni cisla
static void build_number(const char *start, const char *end, TokenType_t type, Token_t *token) {
    size_t len = (size_t)(end - start);
    char *clean = mem_alloc(len + 1);

    // Zkopirujeme cislo bez podrtrzitek a bez 'D'
    size_t j = 0;
    for (const char *p = start; p < end; p++) {
        if (*p == '_' || *p == 'd' || *p == 'D') {
            continue;
        }
        clean[j++] = *p;
    }
    clean[j] = '\0';

    if (type == T_INTLIT) {
        token->val.int_val = strtoll(clean, NULL, 10);
    } else {
        token->val.double_val = strtod(clean, NULL);
    }

    mem_free(clean);
}

static void scan_digit(Token_t *token){
    typedef enum{
        S_ZERO, S_INT, S_INT_U, S_FRAC_START, S_FRAC, S_FRAC_U, S_EXP_START, S_EXP_SIGN, S_EXP, S_EXP_U, S_D
    } digit_state_t;

    TokenType_t token_type = T_INTLIT;
    
    digit_state_t d_state;
    if (*lexer_state.cursor == '0'){
        d_state = S_ZERO;
    } else if (isdigit(*lexer_state.cursor)) {
        d_state = S_INT;
    } else if (*lexer_state.cursor == '.'){
        token_type = T_DLIT;
        d_state = S_FRAC_START;
    } else{
        error_exit(lexer_state.pos_y, lexer_state.pos_x, "invalid scan_digit symbol", ERR_INTERNAL);
    }

    // TODO zjistit jestli ma resit to ze po cisle je nejaky znak co by nedesel a jestli to ma resit parser nebo lexer
    char *cur_token = move_cursor(lexer_state.cursor);
    while (1){
        switch(d_state){
            case S_INT:{
                if (isdigit(*cur_token)){
                    break;
                } else if (*cur_token == '_'){
                    d_state = S_INT_U;
                    break;
                } /*else {
                    lexer_state.cursor = cur_token;
                    build_number(lexer_state.token_start, lexer_state.cursor, token_type, token);
                    populate_token(token, token_type, lexer_state.start_pos_x, lexer_state.start_pos_y);
                    return;
                }*/

                __attribute__((fallthrough));
            }
            case S_ZERO:{
                if ((is_op_char(*cur_token) || is_whitespace(*cur_token) || is_comment(cur_token) || *cur_token == ';' || \
                    *cur_token == '\0' || *cur_token == '\n') && *cur_token != '(' && *cur_token != ':'){ // Tyto dva operatory z is_op_char nechceme
                    lexer_state.cursor = cur_token;
                    build_number(lexer_state.token_start, lexer_state.cursor, token_type, token);
                    populate_token(token, token_type, lexer_state.start_pos_x, lexer_state.start_pos_y);
                    return;
                } else if (*cur_token == '.'){
                    token_type = T_DLIT;
                    d_state = S_FRAC_START;
                } else if (tolower(*cur_token) == 'e'){
                    token_type = T_DLIT;
                    d_state = S_EXP_START;
                    break;
                } else{
                    error_exit(lexer_state.pos_y, lexer_state.pos_x, "only one '0' is allowed", ERR_LEXICAL);
                }
            }break;
            case S_INT_U:{
                if (!isdigit(*cur_token)){
                    error_exit(lexer_state.pos_y, lexer_state.pos_x, "'_' has to be followed by a digit ", ERR_LEXICAL);
                } else{
                    d_state = S_INT;
                }
            } break;
            case S_FRAC_U:
            case S_FRAC_START:{
                if (!isdigit(*cur_token)){
                    error_exit(lexer_state.pos_y, lexer_state.pos_x, "'.' has to be followed by a digit ", ERR_LEXICAL);
                } else{
                    d_state = S_FRAC;
                }
            } break;
            case S_FRAC:{
                if ((is_op_char(*cur_token) || is_whitespace(*cur_token) || is_comment(cur_token) || *cur_token == ';' || \
                    *cur_token == '\0' || *cur_token == '\n') && *cur_token != '(' && *cur_token != ':'){ // Tyto dva operatory z is_op_char nechceme
                    lexer_state.cursor = cur_token;
                    build_number(lexer_state.token_start, lexer_state.cursor, token_type, token);
                    populate_token(token, token_type, lexer_state.start_pos_x, lexer_state.start_pos_y);
                    return;
                } else if (*cur_token == '_'){
                    d_state = S_FRAC_U;
                } else if(tolower(*cur_token) == 'e'){
                    d_state = S_EXP_START;
                } else if (tolower(*cur_token) == 'd'){
                    d_state = S_D;
                } else if (!isdigit(*cur_token)){
                    error_exit(lexer_state.pos_y, lexer_state.pos_x, "only digit symbol is allowed ", ERR_LEXICAL);
                }
            } break;
            case S_EXP_START:{
                if (*cur_token == '+' || *cur_token == '-'){
                    d_state = S_EXP_SIGN;
                } else if (isdigit(*cur_token)){
                    d_state = S_EXP;
                    break;
                } else{
                    error_exit(lexer_state.pos_y, lexer_state.pos_x, "a number, '-' or '+' has to be followed by 'e'", ERR_LEXICAL);
                }
            }break;
            case S_EXP_SIGN:{
                if (!isdigit(*cur_token)){
                    error_exit(lexer_state.pos_y, lexer_state.pos_x, "'-' or '+' has to be followed by a digit ", ERR_LEXICAL);
                } else{
                    d_state = S_EXP;
                }
            }break;
            case S_EXP:{
                if ((is_op_char(*cur_token) || is_whitespace(*cur_token) || is_comment(cur_token) || *cur_token == ';' || \
                    *cur_token == '\0' || *cur_token == '\n') && *cur_token != '(' && *cur_token != ':'){ // Tyto dva operatory z is_op_char nechceme
                    lexer_state.cursor = cur_token;
                    build_number(lexer_state.token_start, lexer_state.cursor, token_type, token);
                    populate_token(token, token_type, lexer_state.start_pos_x, lexer_state.start_pos_y);
                    return;
                } else if (*cur_token == '_'){
                    d_state = S_EXP_U;
                } else if (tolower(*cur_token) == 'd'){
                    d_state = S_D;
                } else if (!isdigit(*cur_token)){
                    error_exit(lexer_state.pos_y, lexer_state.pos_x, "invalid symbol", ERR_LEXICAL);
                }
            } break;
            case S_EXP_U:{
                if (!isdigit(*cur_token)){
                    error_exit(lexer_state.pos_y, lexer_state.pos_x, "'_' has to be followed by a digit ", ERR_LEXICAL);
                } else{
                    d_state = S_EXP;
                }
            }break;
            case S_D:{
                if ((is_op_char(*cur_token) || is_whitespace(*cur_token) || is_comment(cur_token) || *cur_token == ';' || \
                    *cur_token == '\0' || *cur_token == '\n') && *cur_token != '(' && *cur_token != ':'){ // Tyto dva operatory z is_op_char nechceme
                    lexer_state.cursor = cur_token;
                    build_number(lexer_state.token_start, lexer_state.cursor, token_type, token);
                    populate_token(token, token_type, lexer_state.start_pos_x, lexer_state.start_pos_y);
                    return;
                } else{
                    error_exit(lexer_state.pos_y, lexer_state.pos_x, "'D' has to be the last character of a number'", ERR_LEXICAL);
                }
            }
        }

        cur_token = move_cursor(cur_token);
    }
}

// Pomocna funkce na ziskani celeho tokenu
static void next_token(Token_t* token) {
    typedef enum{
        S_US, S_QUOTE, S_MULTI_STR, S_SINGLE_STR, S_AT, S_ID, S_DOT
    } main_state_t;

    // Nastavime zakladni stav pro FSM
    main_state_t state = S_ID;

    lexer_state.cursor = clear_whitespaces(lexer_state.cursor);

    // Pokud se snizil indent, vratime tolik kolik je treba vratit
    if (lexer_state.pending_dedents > 0) {
        lexer_state.pending_dedents--;
        populate_token(token, T_DEDENT, lexer_state.pos_x, lexer_state.pos_y);
        return;
    }

    // Pseudo-state EOF
    if (*lexer_state.cursor == '\0') {
        // Jestli musime vypustit EOL, tak ho vypustime
        if (lexer_state.need_eol_before_eof) {
            lexer_state.need_eol_before_eof = false;
            populate_token(token, T_EOL, lexer_state.pos_x, lexer_state.pos_y);
            return;
        }

        // Jestli soubor skoncil na konci radu neb \n, vypustime DEDENT tokeny takto
        if (lexer_state.indent_top > 0) {
            lexer_state.indent_top--;
            populate_token(token, T_DEDENT, lexer_state.pos_x, lexer_state.pos_y);
            return;
        }
        populate_token(token, T_EOF, lexer_state.pos_x, lexer_state.pos_y);
        return;
    }

    // Pseudo-state to put indent
    if (lexer_state.pending_indent){
        populate_token(token, T_INDENT, lexer_state.pos_x, lexer_state.pos_y);
        lexer_state.pending_indent = false;
        return;
    }


    // Prosli jsme vsechny bile znaky a narazili jsme na token, tudiz uz neni prazdny radek
    lexer_state.first_token_on_line = false;

    // Ulozime si zakladni souradnice
    lexer_state.token_start = lexer_state.cursor; // TODO double check if this is the correct char
    lexer_state.start_pos_x = lexer_state.pos_x;
    lexer_state.start_pos_y = lexer_state.pos_y;

    if (*lexer_state.cursor == '\n' || *lexer_state.cursor == ';'){ // TODO bacha aby to fungovalo spravne s clean whitespaces
        populate_token(token, T_EOL, lexer_state.start_pos_x, lexer_state.start_pos_y);
        lexer_state.cursor = move_cursor(lexer_state.cursor);
        return;
    }

    // Pseudo-state pokud je to jeden z op_chars, tak to padne sem
    if (is_op_char(*lexer_state.cursor) && !is_comment(lexer_state.cursor)){ // technicky tady nemusi byt is_comment toho se zbavi clear_whitespaces
        scan_operator(token);
        lexer_state.cursor = move_cursor(lexer_state.cursor);
        return;
    }

    // Pseudo-state pokud je prvni znak cislo, bude to vzdy cislo
    if (isdigit(*lexer_state.cursor)){
        scan_digit(token);
        return;
    }

    DynString dyn_str = {0}; // TODO zkontrolovat jestli jsem to napsal dobre

    if (*lexer_state.cursor == '_') {
        state = S_US;
        lexer_state.cursor = move_cursor(lexer_state.cursor);
    } else if (*lexer_state.cursor == '.'){
        state = S_DOT;
    } else if (*lexer_state.cursor == '@'){
        state = S_AT;
    } else if (*lexer_state.cursor == '"'){
        dyn_init(&dyn_str);
        state = S_QUOTE;
    } else if (isalnum((unsigned char)(*lexer_state.cursor))){
        state = S_ID;
        lexer_state.cursor = move_cursor(lexer_state.cursor);
    } else {
        error_exit(lexer_state.start_pos_y, lexer_state.start_pos_x, "invalid symbol", ERR_LEXICAL);
    }

    while (1){
        lexer_state.first_token_on_line = false;
        switch (state){
            case S_US:{ 
                // Po podtrzitku musi nasledovat alfa numericke znaky nebo '_'
                if (isalnum((unsigned char)(*lexer_state.cursor)) || *lexer_state.cursor == '_'){
                    state = S_ID;
                } else {
                    error_exit(lexer_state.start_pos_y, lexer_state.start_pos_x,
                               "standalone '_' is not a valid identifier", ERR_LEXICAL);
                }
            } break;
            case S_DOT:{
                char *peek = peek_cursor(lexer_state.cursor);
                // Jestli je po tecke cislo je to digit, jinak je to proste token tecka;
                if (isdigit(*peek)){
                    scan_digit(token);
                } else {
                    lexer_state.cursor = move_cursor(lexer_state.cursor);
                    populate_token(token, T_DOT, lexer_state.start_pos_x, lexer_state.start_pos_y);
                }
                return;
            } break;
            case S_AT:{
                if (is_whitespace(*lexer_state.cursor) || is_comment(lexer_state.cursor) || \
                    *lexer_state.cursor == '\n' || *lexer_state.cursor == '\0'){
                    int len = lexer_state.cursor - lexer_state.token_start;
                    if (len == 5 && memcmp(lexer_state.token_start, "@main", 5) == 0){
                        populate_token(token, T_MAIN, lexer_state.start_pos_x, lexer_state.start_pos_y);
                        return;
                    } else {
                        error_exit(lexer_state.start_pos_y, lexer_state.start_pos_x, "only @main can have '@'", ERR_LEXICAL);
                    }
                }
            } break;
            case S_QUOTE:{
                // Jestli jsou tri uvozovky za sebou, tak je to vice radkovy string, jinak obycejny
                if (*lexer_state.cursor == '"' && *peek_cursor(lexer_state.cursor) == '"' \
                    && *peek_cursor(lexer_state.cursor + 1) == '"'){
                    state = S_MULTI_STR;

                    // Zkonzumujeme ty dve uvozovky
                    lexer_state.cursor = move_cursor(lexer_state.cursor);
                    lexer_state.cursor = move_cursor(lexer_state.cursor);
                } else {
                    state = S_SINGLE_STR;
                }
            } break;
            case S_MULTI_STR:{
                // Pokud posledni tri znaky byli uvozovky nebo je aktualni znak '\0' tak konec stringu nebo error
                if (*lexer_state.cursor == '"' && *(lexer_state.cursor + 1) == '"' \
                    && *(lexer_state.cursor + 2) == '"' && *(lexer_state.cursor + 3) != '"'){
                    char *strlit = mem_alloc(dyn_str.str_len + 1); // Bez 1 uvozovky na konci (pred nama jsou jeste 2)
                    strncpy(strlit, dyn_str.str, dyn_str.str_len);
                    strlit[dyn_str.str_len] = '\0'; // Nastavime vlastni null terminator na konec
                    token->val.str_val = strlit;
                    populate_token(token, T_STRLIT, lexer_state.start_pos_x, lexer_state.start_pos_y);
                    dyn_free(&dyn_str);
                    lexer_state.cursor = move_cursor(lexer_state.cursor); // Uhneme z uvozovkek
                    lexer_state.cursor = move_cursor(lexer_state.cursor); // Uhneme z uvozovkek
                    lexer_state.cursor = move_cursor(lexer_state.cursor); // Uhneme z uvozovkek
                    return;
                } else if (*lexer_state.cursor == '\0'){
                    error_exit(lexer_state.start_pos_y, lexer_state.start_pos_x, "multi-line string did not end", ERR_LEXICAL);
                }
                dyn_append(&dyn_str, *lexer_state.cursor);
            } break;
            case S_SINGLE_STR:{
                // Jestli mame escape char tak zkontrolujeme jestli je platny
                char append_char = *lexer_state.cursor;
                if (*lexer_state.cursor == '\0' || *lexer_state.cursor == '\n'){
                    error_exit(lexer_state.start_pos_y, lexer_state.start_pos_x, "string has to be finished", ERR_LEXICAL);
                } if (*lexer_state.cursor == '\\'){
                    char decoded;
                    lexer_state.cursor = move_cursor(lexer_state.cursor);
                    switch (*lexer_state.cursor) {
                        case 'n':  decoded = '\n'; break;
                        case 'r':  decoded = '\r'; break;
                        case 't':  decoded = '\t'; break;
                        case '\\': decoded = '\\'; break;
                        case '"':  decoded = '"';  break;
                        default:
                            error_exit(lexer_state.pos_y, lexer_state.pos_x, "invalid escape sequence", ERR_LEXICAL);
                    }
                    append_char = decoded;
                } else if (*lexer_state.cursor == '"'){
                    char *strlit = mem_alloc(dyn_str.str_len+1);
                    strncpy(strlit, dyn_str.str, dyn_str.str_len);
                    strlit[dyn_str.str_len] = '\0';
                    token->val.str_val = strlit;
                    populate_token(token, T_STRLIT, lexer_state.start_pos_x, lexer_state.start_pos_y);
                    dyn_free(&dyn_str);
                    lexer_state.cursor = move_cursor(lexer_state.cursor); // Uhneme z uvozovky
                    return;
                }
                dyn_append(&dyn_str, append_char);
            } break;
            case S_ID:{
                if (!(isalnum((unsigned char)(*lexer_state.cursor)) || *lexer_state.cursor == '_')){
                    populate_token(token, T_ID, lexer_state.start_pos_x, lexer_state.start_pos_y);
                    return;
                }
            } break;
        }

        lexer_state.cursor = move_cursor(lexer_state.cursor);
    }
}

void get_token(Token_t *token){
    next_token(token);
}

void peek_token(Token_t *token){
    lexer_state_t state_cpy = lexer_state;

    next_token(token);

    lexer_state = state_cpy;
}

// Init fuknce co nam nacte soubor do pameti
int lexer_init(char *fname){
    FILE *fp = open_file(fname);
    if (fp == NULL){
        return 1;
    }
    lexer_state.cursor = read_file(fp);
    lexer_state.token_start = lexer_state.cursor;
    close_file(fp);

    return 0;
}
