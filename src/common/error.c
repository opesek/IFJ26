/**
 * 
 * File: error.c
 * Author: Július Kundrát
 * Reviewer: Matyáš Vrňák, Adam Frýdek, Ondřej Pešek, Július Kundrát
 * Date: 25.10.26
 * 
 * Description: 
 * 
 */

 #include "ifj_error.h"
 #include "memory.h"
 #include <stdio.h>
 #include <stdlib.h>

// Temporary error_exit function for testing
void error_exit(int line, int col, char* msg, ErrorCode err) {
    fprintf(stderr, "Error %d at (%d:%d): %s\n", err, line, col, msg);
    mem_cleanup();
    exit(err);
}