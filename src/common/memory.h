/**
 * 
 * File: memory.h
 * Author: Július Kundrát
 * Reviewer: Matyáš Vrňák, Adam Frýdek, Odřej Pešek, Július Kundrát
 * Date: 19.10.26
 * 
 * Description: 
 * 
 */

#ifndef MEMORY_H
#define MEMORY_H

#include <stddef.h>


/// @brief Allocates a memory block.
/// @param size Number of bytes to allocate.
/// @return Pointer to the allocated memory.
void* mem_alloc(size_t size);

/// @brief Resizes an allocated memory block.
/// @param ptr Pointer to the memory block to resize.
/// @param size New size of the memory block in bytes.
/// @return Pointer to the resized memory block.
void* mem_realloc(void *ptr, size_t size);

/// @brief Frees an allocated memory block.
/// @param ptr Pointer to the memory block to free.
void mem_free(void *ptr);

/// @brief Frees all memory blocks managed by this module.
void mem_cleanup(void);

#endif