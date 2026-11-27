/**
 *
 * Soubor: token.h
 * Autor: Adam Frýdek
 * Revizor: Matyáš Vrňák
 * Datum: 06.10.26
 *
 * Popis: Definuje štruktúru Token_t, ktorá obsahuje typ tokenu a jeho údaje, a
 * v prípade literálu aj jeho hodnotu.
 *
 */

#ifndef TOKEN_H
#define TOKEN_H

#include <stdbool.h>

typedef enum {
  T_DEF,
  T_DO,
  T_DOUBLE,
  T_ELSE,
  T_IF,
  T_IMPORT,
  T_INT,
  T_RETURN,
  T_STRING,
  T_THEN,
  T_UNIT,
  T_VAL,
  T_VAR,
  T_WHILE,
  T_BOOLEAN,
  T_CASE,
  T_CLASS,
  T_EXTENSION,
  T_FOR,
  T_LIST,
  T_MATCH,
  T_TYPE,
  T_MAIN,
  T_ADD,
  T_SUB,
  T_MUL,
  T_DIV,
  T_LT,
  T_GT,
  T_LE,
  T_GE,
  T_EQ,
  T_NEQ,
  T_LPAR,
  T_RPAR,
  T_COL,
  T_COMMA,
  T_ASS,
  T_DOT,
  T_AND,
  T_OR,
  T_NOT,
  T_TRUE,
  T_FALSE,

  T_ID,
  T_INTLIT,
  T_DLIT,
  T_STRLIT,
  T_ULIT,
  T_EOL,
  T_EOF,
  T_INDENT,
  T_DEDENT
} TokenType_t;

typedef struct {
  TokenType_t type;
  char *token_string; // vrácený lexerem
  int pos_x;          // pozice na řádku
  int pos_y;          // číslo řádku
  int token_length;
  union {
    int int_val;
    double double_val;
    char *str_val; // pokud je řetězec alokovaný lexerem
    bool bool_val;
  } val;
} Token_t;

#endif