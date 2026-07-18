#ifndef COMMON_COMMON_H
#define COMMON_COMMON_H

#include <stdarg.h>
#include <stdint.h>

/**
 * @defgroup REGISTER_MACRO macros to reduce typing later on
 *
 * TODO: move it out of here
 *
 * @{
 */
#define REGISTER_32(ADDRESS)                (*((volatile uint32_t *)(ADDRESS)))
#define REGISTER_16(ADDRESS)                (*((volatile uint16_t *)(ADDRESS)))
#define REGISTER_8(ADDRESS)                 (*((volatile uint8_t *)(ADDRESS)))

/** @} */

/**
 * @defgroup BIT_OPERATIONS bit operations macro
 *
 * TODO: move it out of here
 *
 * @{
 */

#define BIT(_n) (1 << (_n))

/** @} */

/**
 * @defgroup LD_EXTERNAL linker script externals
 *
 * TODO: move it out of here
 *
 * @{
 */

extern unsigned char  INIT_DATA_VALUES;
extern unsigned char  INIT_DATA_START;
extern unsigned char  INIT_DATA_END;
extern unsigned char  BSS_START;
extern unsigned char  BSS_END;
extern unsigned char  HEAP_START;
extern unsigned char  HEAP_END;
extern unsigned char  STACK_START;
extern unsigned char  STACK_END;

/** @} */

/**
 * @brief      initialize memory with given value
 *
 * @param      ptr    pointer to memory
 * @param[in]  value  init value
 * @param[in]  size   memory size
 */
void memset(void *ptr, const uint8_t value, uint32_t size);

/**
 * @brief      copy memory chunk
 *
 * @param      dst   destination memory ptr
 * @param      src   source memory ptr
 * @param[in]  n     memory size
 */
void memcpy(void *dst, const void *src, uint32_t n);

/**
 * @brief      compare memory chunks
 *
 * @param[in]  ptr1  first chunk ptr
 * @param[in]  ptr2  second chunk ptr
 * @param[in]  n     chunks size
 *
 * @return     negative/positive if not equal, otherwise 0
 */
int memcmp(const void *ptr1, const void *ptr2, uint32_t n);

#endif
