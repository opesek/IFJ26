/**
 * 
 * Soubor: dynstring.c
 * Autor: Adam Frýdek
 * Revizor: Matyáš Vrňák
 * Datum: 10.10.26
 * 
 * Popis: Pomocné funkce pro dynamické řetězce
 * 
 */

 #include "dynstring.h"
 #include "memory.h"
 #include <stdlib.h>


 /* Pro dynamickou inicializaci struktury řetězce */
 int dyn_init(DynString *s){

    s->str_len = 0;
    s->str = mem_alloc(1);

    /* Ošetření chyby při selhání alokace */
    if (s->str == NULL)
    {
        return 99;
    }

    s->str[0] = '\0';

    return 0;
 }

/* Funkce pro připojení znaku do dynamické struktury řetězce */
 int dyn_append(DynString *s, char new_char){

    char *temp_str = mem_realloc(s->str, s->str_len+2);

    /* Ošetření chyby při selhání alokace  */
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

 /* Pro uvolnění dynamické struktury řetězce  */
 int dyn_free(DynString *s){
    s->str_len = 0;
    mem_free(s->str);
    s->str = NULL;

    return 0;
 }