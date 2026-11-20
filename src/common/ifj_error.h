/**
 * 
 * File: error.h
 * Author: Matyáš Vrňák, Adam Frýdek, Ondřej Pešek, Július Kundrát
 * Reviewer: Matyáš Vrňák, Adam Frýdek, Ondřej Pešek, Július Kundrát
 * Date: 10.10.26
 * 
 * Description: 
 * 
 */

#ifndef ERROR_H
#define ERROR_H

#include "dynstring.h"

typedef enum {
    ERR_NONE = 0,
    ERR_LEXICAL = 1,       // Lexikalna chyba (chybny lexem, komentare alebo odsadenie)
    ERR_SYNTAX = 2,        // Syntakticka chyba (chyba prolog, zla struktura blokov/odsadenia)
    ERR_SEM_UNDEF = 3,     // Nedefinovana funkcia/premenna, chybajuca @main
    ERR_SEM_REDEF = 4,     // Redefinicia funkcie/premennej
    ERR_SEM_ARGS = 5,      // Zlý počet/typ argumentov volania, parametre pri @main
    ERR_SEM_TYPE = 6,      // Nespravny pocet/typ argumentov pri volani funckie
    ERR_SEM_MUT = 7,       // Zapis do nemodifikovatelnej premennej/parametra (val)
    ERR_SEM_OTHER = 10,    // Ostatne semanticke chyby (nepovoleny return, nulovy krok v rozsahu)
    ERR_INTERNAL = 99      // Interna chyba (zlyhanie malloc a pod.)
} ErrorCode;

void error_exit(int line, int col, char* msg, ErrorCode err) __attribute__((noreturn));

#endif