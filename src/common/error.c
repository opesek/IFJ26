/**
 * 
 * Soubor: error.c
 * Autor: Július Kundrát
 * Revizoři: Matyáš Vrňák, Adam Frýdek, Ondřej Pešek, Július Kundrát
 * Datum: 25.10.26
 * 
 * Popis: Jednoduchý program pro vypsání chybové hlášky na stderr, uvolnění paměti
 * pomocí memory.h a ukončení programu s chybovým kódem 'err'
 */

 #include "ifj_error.h"
 #include "memory.h"
 #include <stdio.h>
 #include <stdlib.h>
 #include <string.h>

// vypíše chybovou hlášku podle zadaných parametrů, uvolní paměť a ukončí program s kódem "err"
void error_exit(int line, int col, char* msg, ErrorCode err) {
    char err_str[15]; // Nejdelší řetězec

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