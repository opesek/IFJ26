/**
 * 
 * File: memory.c
 * Author: Július Kundrát
 * Reviewer: Matyáš Vrňák, Adam Frýdek, Odřej Pešek, Július Kundrát
 * Date: 19.10.26
 * 
 * Description: 
 * 
 */

#include "memory.h"
#include "error.h"
#include <stdlib.h>
#include <string.h>

// Block header
typedef struct MemBlock_t {
    struct MemBlock_t *prev;
    struct MemBlock_t *next;
} MemBlock;

// Pointer to the first allocated block in Block DLL
static MemBlock *head = NULL;


void *mem_alloc(size_t size) {

    // Allocate memory for the block header and the requested size
    MemBlock *block = calloc(1, sizeof(MemBlock) + size);
    if (block == NULL) {
        error_fatal(ERR_INTERNAL, 0, "Zlyhala alokacia pamate (Out of memory)");
    }

    // Link the new block at the start of the DLL
    block->prev = NULL;
    block->next = head;
    if (head != NULL) {
        head->prev = block;
    }
    head = block;

    return (void *)(block + 1); // Get data pointer
}

void *mem_realloc(void *ptr, size_t new_size) {
    if (ptr == NULL) {
        return mem_alloc(new_size);
    }

    // Get header pointer
    MemBlock *old_block = ((MemBlock *)ptr) - 1;

    // Unlink old block from DLL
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
        // Link old block back to ensure proper cleanup
        old_block->prev = NULL;
        old_block->next = head;
        if (head != NULL) head->prev = old_block;
        head = old_block;
        error_exit(-1, -1, "Memory Allocation Failed", ERR_INTERNAL);
    }

    // Link new block at the start of DLL
    new_block->prev = NULL;
    new_block->next = head;
    if (head != NULL) {
        head->prev = new_block;
    }
    head = new_block;

    return (void *)(new_block + 1); // Get data pointer
}

void mem_free(void* ptr){
    if(ptr == NULL) return;

    MemBlock* block = ((MemBlock*)ptr)-1;
    
    // Link remaining blocks in DLL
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

    // Free all blocks in DLL
    while(current != NULL){
        MemBlock* next = current->next;
        free(current);
        current = next;
    }
    head = NULL;
}