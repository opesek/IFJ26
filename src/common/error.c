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

// prints error message based on given parameters, frees memory and exits with "err"
void error_exit(int line, int col, char* msg, ErrorCode err) {
    if(col == -1){
        if(line == -1){
            fprintf(stderr, "Error %d: %s\n", err, line, col, msg);
        }else{
            fprintf(stderr, "Error %d at line %d: %s\n", err, line, msg);
        }
    }else{
        fprintf(stderr, "Error %d at (%d:%d): %s\n", err, line, col, msg);
    }

    mem_cleanup();
    exit(err);
}