/**
 * 
 * Soubor: error.h
 * Autor: Matyáš Vrňák, Adam Frýdek, Ondřej Pešek, Július Kundrát
 * Revizoři: Matyáš Vrňák, Adam Frýdek, Ondřej Pešek, Július Kundrát
 * Datum: 10.10.26
 * 
 * Popis: 
 * 
 */

#ifndef ERROR_H
#define ERROR_H

#include "dynstring.h"

typedef enum {
    ERR_NONE = 0,
    ERR_LEXICAL = 1,       // Lexikálna chyba (chybný lexém, komentáre alebo odsadenie)
    ERR_SYNTAX = 2,        // Syntaktická chyba (chyba prológ, zlá štruktúra blokov/odsadenia)
    ERR_SEM_UNDEF = 3,     // Nedefinovaná funkcia/premenná, chýbajúca @main
    ERR_SEM_REDEF = 4,     // Redefinícia funkcie/premennej
    ERR_SEM_ARGS = 5,      // Zlý počet/typ argumentov volania, parametre pri @main
    ERR_SEM_TYPE = 6,      // Nesprávny počet/typ argumentov pri volaní funkcie
    ERR_SEM_MUT = 7,       // Zápis do nemodifikovateľnej premennej/parametra (val)
    ERR_SEM_OTHER = 10,    // Ostatné sémantické chyby (nepovolený return, nulový krok v rozsahu)
    ERR_INTERNAL = 99      // Interná chyba (zlyhanie malloc a pod.)
} ErrorCode;

void error_exit(int line, int col, char* msg, ErrorCode err) __attribute__((noreturn));

#endif