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
   DEF, DO, DOUBLE, ELSE, IF, IMPORT, 
   INT, RETURN, STRING, THEN, UNIT, VAL, 
   VAR, WHILE, BOOLEAN, CASE, CLASS, 
   EXTENSION, LIST, MATCH, TYPE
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

