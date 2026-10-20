/**
 * 
 * File: dynstring.h
 * Author: Adam Frýdek,
 * Reviewer: Matyáš Vrňák, Ondřej Pešek, Július Kundrát
 * Date: 10.10.26
 * 
 * Description: Hlavičkový soubor pro pomocné funkce pro práci s dynamickými stringy
 * 
 */

#ifndef DYNSTRING_H
#define DYNSTRING_H

typedef struct {
    int str_len;
    char *str;
} DynString;


int dyn_init(DynString *s);

int dyn_append(DynString *s, char new_char);

int dyn_free(DynString *s);


#endif

