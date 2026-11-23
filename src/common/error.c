/**
 * 
 * File: error.c
 * Author: Július Kundrát
 * Reviewer: Matyáš Vrňák, Adam Frýdek, Ondřej Pešek, Július Kundrát
 * Date: 25.10.26
 * 
 * Description: Simple program to print error message on stderr, free the memory
 * using memory.h and exit the code with 'err' error code
 */

 #include "ifj_error.h"
 #include "memory.h"
 #include <stdio.h>
 #include <stdlib.h>
 #include <string.h>

/*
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
*/

// prints error message based on given parameters, frees memory and exits with "err"
void error_exit(int line, int col, char* msg, ErrorCode err) {
    char err_str[15]; // Nejdelsi string

    switch (err){
        case ERR_NONE: strcpy(err_str, "None"); break;
        case ERR_LEXICAL: strcpy(err_str, "Lexical"); break;
        case ERR_SYNTAX: strcpy(err_str, "Syntax"); break;
        case ERR_SEM_UNDEF: strcpy(err_str, "Undefine"); break;
        case ERR_SEM_REDEF: strcpy(err_str, "Redefined"); break;
        case ERR_SEM_ARGS: strcpy(err_str, "Arguments"); break;
        case ERR_SEM_TYPE: strcpy(err_str, "Call arguments"); break;
        case ERR_SEM_MUT: strcpy(err_str, "Immutable"); break;
        case ERR_SEM_OTHER: strcpy(err_str, "Semantic"); break;
        case ERR_INTERNAL: strcpy(err_str, "Internal"); break;
    }

    if(col == -1){
        if(line == -1){
            fprintf(stderr, "%s error: %s\n", err_str, msg);
        }else{
            fprintf(stderr, "%s error at line %d: %s\n", err_str, line, msg);
        }
    }else{
        fprintf(stderr, "%s error at (%d:%d): %s\n", err_str, line, col, msg);
    }

    mem_cleanup();
    exit(err);
}