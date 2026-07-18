#ifndef KERNEL_MEMORY_H
#define KERNEL_MEMORY_H

#include "common/common.h"
#include "common/def.h"

/**
 * @brief      general heap initialization
 * NOTE: MUST be called before any heap allocation
 */
void heap_init(void);

/**
 * @brief      allocated new memory cell
 *
 * @param      size  number of bytes to be allocated
 *
 * @return     pointer to allocated cell data
 */
void *cell_alloc(const uint32_t size);

/**
 * @brief      move allocated memory
 *
 * @param      ptr   allocated cell data
 * @param      size  number of bytes to be allocated at new location
 *
 * @return     pointer to allocated cell data
 */
void *cell_realloc(void* ptr, const uint32_t size);

/**
 * @brief      deallocate cell
 *
 * @param      ptr   allocated cell data
 */
void cell_free(void* ptr);

#endif
