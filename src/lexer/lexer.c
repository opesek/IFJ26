/**
 * 
 * Soubor: lexer.c
 * Autor: Adam Frýdek
 * Revizor: Matyáš Vrňák
 * Datum: 06.10.26
 * 
 * Popis: lexikální analyzátor, Načte celý zdrojový soubor do paměti a pomocí konečného automatu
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
    char *cursor; // Kurzor ukazuje na aktivní adresu v paměti (načetli jsme si soubor do paměti)
    int pos_y; // souřadnice kurzoru
    int pos_x;

    char *token_start; // Jak budeme stavět token tak to půjde od token_start po kurzor
    int start_pos_y; // Souřadnice začátku tokenu
    int start_pos_x; 

    int indent_stack[MAX_INDENT_DEPTH]; // zásobník odsazení
    int indent_top;                     // index vrcholu zásobníku
    int pending_dedents;                // kolik T_DEDENT ještě musíme vrátit
    bool pending_indent;
    int logical_line_indent;
    bool first_token_on_line;  // Na zjištění jestli je to první token na řádku nebo ne

    int paren_depth; // počet vnořených závorek

    int comment_depth; // počet vnořených komentářů

    bool multiline_comment; // pokud je komentář na více řádků tak za ním nic nesmí být

    bool need_eol_before_eof; // Pokud skončil soubor na konci tokenu, musíme spustit ještě jeden EOL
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

static char *token_keywords[] = {
    "def", "do", "Double", "else", "if", "import", "Int", "return",
    "String", "then", "Unit", "val", "var", "while",

    // rozšíření
    "Boolean", "case", "class", "extension", "for", "List", "match", "type", 

    // ostatní klíčová slova tokenu, odpovídající Token_t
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

// Znaky značící další token, tak se rozlomí na vlastní token
static char op_chars[] = {
    ':', ',', '(', ')', '+', '-', '*', '/', '<', '>', '=', '!', '&', '|',
    '\0'
};

// Otevření souboru pro lexikální analýzu
static FILE* open_file(char *fname) {
    if (fname == NULL) {
        return stdin;
    }

    FILE *file = fopen(fname, "r");
    if (file == NULL) {
        error_exit(-1, -1, "could not open file", ERR_INTERNAL);
    }

    return file;
}

// Přečteme celý soubor do paměti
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

// Pomocná funkce na nalezení TokenType_t tokenu, máme správně seřazené token_keywords vůči TokenType_T
static TokenType_t find_token_type(char *str){
    for (int i = 0; token_keywords[i] != NULL; i++){
        if (strcmp(str, token_keywords[i]) == 0){
            return (TokenType_t)i;
        }
    }

    return T_ID;
}

// Pomocná funkce na nahlédnutí do dalšího znaku
static char *peek_cursor(char *cursor) {
    return ++cursor;
}


// Pomocná funkce na pohyb kurzoru a upravení souřadnic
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

// Pomocná funkce na zjištění zda tečka za číslem začíná přístup ke členu (např. 5.toString, 3.14.floor)
static bool is_dot_call(const char *cur) {
    return *cur == '.' && (isalpha((unsigned char)(*(cur+1))) || *(cur+1) == '_');
}

// Pomocná funkce co přeskočí všechny znaky které se mají přeskočit, popřípadě se vrátí zpátky o jeden znak pokud je to potřeba
static bool is_whitespace(char c) {
    if (lexer_state.first_token_on_line)
        return (c == ' ' || c == '\r' || c == '\n');

    if (lexer_state.paren_depth > 0)
        return (c == ' ' || c == '\t' || c == '\r' || c == '\n');

    return (c == ' ' || c == '\t' || c == '\r');
}

// Pomocná funkce na zjištění komentáře, 0- není, 1-jednořádkový, 2-víceřádkový
static int is_comment(char *cursor){
    if (*cursor == '/' && *(cursor+1) == '/'){
        return ONE_LINE_COMMENT;
    }
    if (*cursor == '/' && *(cursor+1) == '*'){
        return MULTI_LINE_COMMENT;
    }
    return NO_COMMENT;
}

// Přeskočení všech bílých znaků a komentářů pokud následují za bílými znaky
static char *clear_whitespaces(char *cursor){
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
                    // Jestli jsme se zastavili na tabulátoru je to chyba
                    if (*cursor == '\t'){
                        error_exit(lexer_state.pos_y, lexer_state.pos_x, "tabulator can't be used as an indent", ERR_LEXICAL);
                    }

                    if (*cursor == '\0'){
                        spaces = 0;
                    }

                    // Pokud jsme v závorkách, musíme mít víc mezer na začátku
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
                        cursor = move_cursor(cursor); // přeskočíme oba dva znaky
                        cursor = move_cursor(cursor);
                    } else if (cursor[0] == '*' && cursor[1] == '/') {
                        depth--;
                        cursor = move_cursor(cursor);
                        cursor = move_cursor(cursor);
                    } else {
                        cursor = move_cursor(cursor);
                    }
                }

                if (do_eol)
                    lexer_state.first_token_on_line = false;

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
                continue;
            } break;
        }

        cursor = move_cursor(cursor);
    }

    return cursor;
}

// Pomocná funkce na poznání jestli je znak stop_char
static bool is_op_char(char c){
    for (int i = 0; op_chars[i] != '\0'; i++){
        if (c == op_chars[i]){
            return true;
        }
    }

    return false;
}

// Funkce na naplnění tokenu, pokud není řetězec nastaví se NULL
static void populate_token(Token_t* token, TokenType_t token_type, int pos_x, int pos_y){
    // Uvolníme poslední token_string, aby nám neplaval v paměti
    token->token_length = 0;
    token->token_string = NULL;

    switch (token_type){
        case T_STRLIT:{
            int len = strlen(token->val.str_val);
            token->token_length = len;
        } break;
        case T_ID:{
            int len = lexer_state.cursor - lexer_state.token_start; // Odečteme od sebe adresy
            char *str = mem_alloc(len + 1);
            strncpy(str, lexer_state.token_start, len);
            str[len] = '\0';

            token->token_string = str;
            token->type = find_token_type(str);
            token->pos_x = pos_x;
            token->pos_y = pos_y;

            lexer_state.need_eol_before_eof = true; // odešel reálný token, potřebujeme EOL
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

// Funkce na určení operátorů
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
            // Toto je celkem hnusný trik, ale nenapadlo mě jak jinak to vyřešit
            char next_char_temp = *(lexer_state.cursor + 1); // Uložíme si obsah 
            *(lexer_state.cursor+1) = '\0';

            populate_token(token, find_token_type(lexer_state.cursor), lexer_state.start_pos_x, lexer_state.start_pos_y);

            *(lexer_state.cursor+1) = next_char_temp;
            return;
        }
    }
}

// Pomocná funkce na postavení čísla
static void build_number(const char *start, const char *end, TokenType_t type, Token_t *token) {
    size_t len = (size_t)(end - start);
    char *clean = mem_alloc(len + 1);

    // Zkopírujeme číslo bez podtržítek a bez 'D'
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

    char *cur_token = move_cursor(lexer_state.cursor);
    while (1){
        switch(d_state){
            case S_INT:{
                if (isdigit(*cur_token)){
                    break;
                } else if (*cur_token == '_'){
                    d_state = S_INT_U;
                    break;
                }

                __attribute__((fallthrough));
            }
            case S_ZERO:{
                if ((is_op_char(*cur_token) || is_whitespace(*cur_token) || is_comment(cur_token) || *cur_token == ';' || \
                    *cur_token == '\0' || *cur_token == '\n' || is_dot_call(cur_token)) && *cur_token != '(' && *cur_token != ':'){ // Tyto dva operátory z is_op_char nechceme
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
                    *cur_token == '\0' || *cur_token == '\n' || is_dot_call(cur_token)) && *cur_token != '(' && *cur_token != ':'){ // Tyto dva operátory z is_op_char nechceme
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
                    *cur_token == '\0' || *cur_token == '\n' || is_dot_call(cur_token)) && *cur_token != '(' && *cur_token != ':'){ // Tyto dva operátory z is_op_char nechceme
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
                    *cur_token == '\0' || *cur_token == '\n' || is_dot_call(cur_token)) && *cur_token != '(' && *cur_token != ':'){ // Tyto dva operátory z is_op_char nechceme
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

// Pomocná funkce na získání celého tokenu
static void next_token(Token_t* token) {
    typedef enum{
        S_US, S_QUOTE, S_MULTI_STR, S_SINGLE_STR, S_AT, S_ID, S_DOT
    } main_state_t;

    // Nastavíme základní stav pro FSM
    main_state_t state = S_ID;

    lexer_state.cursor = clear_whitespaces(lexer_state.cursor);

    // Pokud se snížilo odsazení, vrátíme tolik kolik je třeba vrátit
    if (lexer_state.pending_dedents > 0) {
        lexer_state.pending_dedents--;
        populate_token(token, T_DEDENT, lexer_state.pos_x, lexer_state.pos_y);
        return;
    }

    // Pseudo-stav EOF
    if (*lexer_state.cursor == '\0') {
        // Jestli musíme vypustit EOL, tak ho vypustíme
        if (lexer_state.need_eol_before_eof) {
            lexer_state.need_eol_before_eof = false;
            populate_token(token, T_EOL, lexer_state.pos_x, lexer_state.pos_y);
            return;
        }

        // Jestli soubor skončil na konci řádku (\n), vypustíme DEDENT tokeny takto
        if (lexer_state.indent_top > 0) {
            lexer_state.indent_top--;
            populate_token(token, T_DEDENT, lexer_state.pos_x, lexer_state.pos_y);
            return;
        }
        populate_token(token, T_EOF, lexer_state.pos_x, lexer_state.pos_y);
        return;
    }

    // Pseudo-stav na vysazení odsazení
    if (lexer_state.pending_indent){
        populate_token(token, T_INDENT, lexer_state.pos_x, lexer_state.pos_y);
        lexer_state.pending_indent = false;
        return;
    }


    // Prošli jsme všechny bílé znaky a narazili jsme na token, tudíž už není prázdný řádek
    lexer_state.first_token_on_line = false;

    // Uložíme si základní souřadnice
    lexer_state.token_start = lexer_state.cursor;
    lexer_state.start_pos_x = lexer_state.pos_x;
    lexer_state.start_pos_y = lexer_state.pos_y;

    if (*lexer_state.cursor == '\n' || *lexer_state.cursor == ';'){
        populate_token(token, T_EOL, lexer_state.start_pos_x, lexer_state.start_pos_y);
        lexer_state.cursor = move_cursor(lexer_state.cursor);
        return;
    }

    // Pseudo-stav pokud je to jeden z op_chars, tak to padne sem
    if (is_op_char(*lexer_state.cursor) && !is_comment(lexer_state.cursor)){
        scan_operator(token);
        lexer_state.cursor = move_cursor(lexer_state.cursor);
        return;
    }

    // Pseudo-stav pokud je první znak číslo, bude to vždy číslo
    if (isdigit(*lexer_state.cursor)){
        scan_digit(token);
        return;
    }

    DynString dyn_str = {0};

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
                // Po podtržítku musí následovat alfanumerické znaky nebo '_'
                if (isalnum((unsigned char)(*lexer_state.cursor)) || *lexer_state.cursor == '_'){
                    state = S_ID;
                } else {
                    error_exit(lexer_state.start_pos_y, lexer_state.start_pos_x,
                               "standalone '_' is not a valid identifier", ERR_LEXICAL);
                }
            } break;
            case S_DOT:{
                char *peek = peek_cursor(lexer_state.cursor);
                // Jestli je po tečce číslo je to číslice, jinak je to prostě token tečka;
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
                // Jestli jsou tři uvozovky za sebou, tak je to víceřádkový řetězec, jinak obyčejný
                if (*lexer_state.cursor == '"' && *peek_cursor(lexer_state.cursor) == '"' \
                    && *peek_cursor(lexer_state.cursor + 1) == '"'){
                    state = S_MULTI_STR;

                    // Zkonzumujeme ty dvě uvozovky
                    lexer_state.cursor = move_cursor(lexer_state.cursor);
                    lexer_state.cursor = move_cursor(lexer_state.cursor);
                } else {
                    state = S_SINGLE_STR;
                }
            } break;
            case S_MULTI_STR:{
                // Pokud poslední tři znaky byly uvozovky nebo je aktuální znak '\0' tak konec řetězce nebo chyba
                if (*lexer_state.cursor == '"' && *(lexer_state.cursor + 1) == '"' \
                    && *(lexer_state.cursor + 2) == '"' && *(lexer_state.cursor + 3) != '"'){
                    char *strlit = mem_alloc(dyn_str.str_len + 1); // Bez 1 uvozovky na konci (před námi jsou ještě 2)
                    strncpy(strlit, dyn_str.str, dyn_str.str_len);
                    strlit[dyn_str.str_len] = '\0'; // Nastavíme vlastní nulový terminátor na konec
                    token->val.str_val = strlit;
                    populate_token(token, T_STRLIT, lexer_state.start_pos_x, lexer_state.start_pos_y);
                    dyn_free(&dyn_str);
                    lexer_state.cursor = move_cursor(lexer_state.cursor); // Uhneme z uvozovek
                    lexer_state.cursor = move_cursor(lexer_state.cursor); // Uhneme z uvozovek
                    lexer_state.cursor = move_cursor(lexer_state.cursor); // Uhneme z uvozovek
                    return;
                } else if (*lexer_state.cursor == '\0'){
                    error_exit(lexer_state.start_pos_y, lexer_state.start_pos_x, "multi-line string did not end", ERR_LEXICAL);
                }
                dyn_append(&dyn_str, *lexer_state.cursor);
            } break;
            case S_SINGLE_STR:{
                // Jestli máme escape znak tak zkontrolujeme jestli je platný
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

// Inicializační funkce co nám načte soubor do paměti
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