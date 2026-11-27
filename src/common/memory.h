/**
 * 
 * Soubor: memory.h
 * Autor: Július Kundrát
 * Revizoři: Matyáš Vrňák, Adam Frýdek, Odřej Pešek, Július Kundrát
 * Datum: 19.10.26
 * 
 * Popis: 
 * 
 */

#ifndef MEMORY_H
#define MEMORY_H

#include <stddef.h>


/// @brief Alokuje blok paměti.
/// @param size Počet bytů k alokaci.
/// @return Ukazatel na alokovanou paměť.
void* mem_alloc(size_t size);

/// @brief Změní velikost alokovaného bloku paměti.
/// @param ptr Ukazatel na blok paměti, jehož velikost se má změnit.
/// @param size Nová velikost bloku paměti v bytech.
/// @return Ukazatel na blok paměti se změněnou velikostí.
void* mem_realloc(void *ptr, size_t size);

/// @brief Uvolní alokovaný blok paměti.
/// @param ptr Ukazatel na blok paměti, který se má uvolnit.
void mem_free(void *ptr);

/// @brief Uvolní všechny bloky paměti spravované tímto modulem.
void mem_cleanup(void);

#endif