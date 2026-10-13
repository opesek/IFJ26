/**
 * 
 * File: token.h
 * Author: Adam Frýdek
 * Reviewer: Matyáš Vrňák
 * Date: 06.10.26
 * 
 * Description: 
 * 
 */

typedef enum {
   T_DEF, T_DO, T_DOUBLE, T_ELSE, T_IF, T_IMPORT, 
   T_INT, T_RETURN, T_STRING, T_THEN, T_UNIT, T_VAL, 
   T_VAR, T_WHILE, T_BOOLEAN, T_CASE, T_CLASS, 
   T_EXTENSION, T_FOR, T_LIST, T_MATCH, T_TYPE,
   T_ADD, T_SUB,
   T_MUL, T_DIV,
   T_LT, T_GT,
   T_LE, T_GE,
   T_EQ, T_NEQ,
   T_LPAR, T_RPAR,
   T_ID,
   T_INTLIT, T_DLIT, T_STRLIT,
   T_COL, T_COMMA, T_EOL, T_EOF,
   T_INDENT
} token_type;

const char *keywords[] = {
   "def", "do", "Double", "else", "if", "import",
   "Int", "return", "String", "then", "Unit", "val",
   "var", "while", "Boolean", "case", "class",
   "extension", "for", "List", "match", "type"
};
typedef struct {
   char *token_string;
   int token_length;
   token_type type;
   int pos_x; // pozice na řádku
   int pos_y; // číslo řádku
}  token_struct;
 /*
 
    Tento soubor bude obsahovat enum s moznymi tokeny a strukturu se kterou bude pracovat parser a expression a bude obsahovat potrebne data,
    jako treba radek, sloupec, token, raw, cesalna hodnota aspol. 
 
 */

