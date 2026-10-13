/**
 * 
 * File: dynstring.h
 * Author: Adam Frýdek,
 * Reviewer: Matyáš Vrňák, Odřej Pešek, Július Kundrát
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
} dyn_struct;


int dyn_init(dyn_struct *s);

int dyn_append(dyn_struct *s, char new_char);

int dyn_free(dyn_struct *s);


#endif

