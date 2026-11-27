/**
 * 
 * Soubor: memory.c
 * Autor: Július Kundrát
 * Revizoři: Matyáš Vrňák, Adam Frýdek, Odřej Pešek, Július Kundrát
 * Datum: 19.10.26
 * 
 * Popis: 
 * 
 */

#include "memory.h"
#include "ifj_error.h"
#include <stdlib.h>
#include <string.h>

// Hlavička bloku
typedef struct MemBlock_t {
    struct MemBlock_t *prev;
    struct MemBlock_t *next;
} MemBlock;

// Ukazatel na první alokovaný blok v obousměrném seznamu bloků
static MemBlock *head = NULL;


void *mem_alloc(size_t size) {

    // Alokujeme paměť pro hlavičku bloku a požadovanou velikost
    MemBlock *block = calloc(1, sizeof(MemBlock) + size);
    if (block == NULL) {
        error_exit(-1, -1, "Memory Allocation Failed", ERR_INTERNAL);
    }

    // Připojíme nový blok na začátek seznamu
    block->prev = NULL;
    block->next = head;
    if (head != NULL) {
        head->prev = block;
    }
    head = block;

    return (void *)(block + 1); // Získáme ukazatel na data
}

void *mem_realloc(void *ptr, size_t new_size) {
    if (ptr == NULL) {
        return mem_alloc(new_size);
    }

    // Získáme ukazatel na hlavičku
    MemBlock *old_block = ((MemBlock *)ptr) - 1;

    // Odpojíme starý blok ze seznamu
    if (old_block->prev != NULL) {
        old_block->prev->next = old_block->next;
    } else {
        head = old_block->next;
    }
    if (old_block->next != NULL) {
        old_block->next->prev = old_block->prev;
    }

    MemBlock *new_block = realloc(old_block, sizeof(MemBlock) + new_size);
    if (new_block == NULL) {
        // Připojíme starý blok zpět, aby bylo zajištěno správné uvolnění
        old_block->prev = NULL;
        old_block->next = head;
        if (head != NULL) head->prev = old_block;
        head = old_block;
        error_exit(-1, -1, "Memory Allocation Failed", ERR_INTERNAL);
    }

    // Připojíme nový blok na začátek seznamu
    new_block->prev = NULL;
    new_block->next = head;
    if (head != NULL) {
        head->prev = new_block;
    }
    head = new_block;

    return (void *)(new_block + 1); // Získáme ukazatel na data
}

void mem_free(void* ptr){
    if(ptr == NULL) return;

    MemBlock* block = ((MemBlock*)ptr)-1;
    
    // Propojíme zbývající bloky v seznamu
    if(block->prev != NULL){
        block->prev->next = block->next;
    } else {
        head = block->next;
    }
    if(block->next != NULL){
        block->next->prev = block->prev;
    }

    free(block);
}

void mem_cleanup(void){

    MemBlock* current = head;

    // Uvolníme všechny bloky v seznamu
    while(current != NULL){
        MemBlock* next = current->next;
        free(current);
        current = next;
    }
    head = NULL;
}