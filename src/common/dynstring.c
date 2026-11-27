/**
 * 
 * File: dynstring.c
 * Author: Adam Frýdek
 * Reviewer: Matyáš Vrňák
 * Date: 10.10.26
 * 
 * Description: Supportive function for dynamic strings
 * 
 */

 #include "dynstring.h"
 #include "memory.h"
 #include <stdlib.h>


 /* For dynamic inicalization of string structure */
 int dyn_init(DynString *s){

    s->str_len = 0;
    s->str = mem_alloc(1);

    /* Error handle for allocation faults */
    if (s->str == NULL)
    {
        return 99;
    }

    s->str[0] = '\0';

    return 0;
 }

/* Function for appending into a dynamic string structure */
 int dyn_append(DynString *s, char new_char){

    char *temp_str = mem_realloc(s->str, s->str_len+2);

    /* Error handle for allocation faults  */
    if (temp_str == NULL)
    {
        return 99;
    }
    
    s->str = temp_str;
    s->str[s->str_len] = new_char;
    s->str_len++;
    s->str[s->str_len] = '\0';

    return 0;
 }

 /* For freeing dynamic string structure  */
 int dyn_free(DynString *s){
    s->str_len = 0;
    mem_free(s->str);
    s->str = NULL;

    return 0;
 }