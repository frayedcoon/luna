#include "kernel/memory.h"
#include "arch/svc.h"
#include "kernel/thread.h"
#include "arch/context.h"

extern scheduler_ifc *scheduler;

/* --- TLSF 1MB Configuration --- */
//! 8-byte alignment
#define ALIGN_SIZE_LOG2 3  
#define ALIGN_SIZE      (1 << ALIGN_SIZE_LOG2)
#define ALIGN_MASK      (ALIGN_SIZE - 1)

//! Covers up to 1MB (2^20 bytes)
#define FL_INDEX_MAX    20 
//! Smallest block class starts at 64 bytes (2^6)
#define FL_INDEX_SHIFT  6  
#define FL_INDEX_COUNT  (FL_INDEX_MAX - FL_INDEX_SHIFT + 1)

//! 8 sub-bins per power-of-2 bin
#define SL_INDEX_LOG2   3  
#define SL_INDEX_COUNT  (1 << SL_INDEX_LOG2)

#define ALIGN_UP(size)  (((size) + ALIGN_MASK) & ~ALIGN_MASK)

/* Upgraded Block structure with 32-bit size tracking */
typedef struct block_hdr_t {
    struct block_hdr_t* prev_phys;

    /* size updated to uint32_t to support blocks > 64KB (up to 1MB) */
    uint32_t size;

    struct block_hdr_t* next_free;
    struct block_hdr_t* prev_free;
} __attribute__((packed, aligned(4))) block_hdr;

#define BLOCK_HDR_SIZE  (sizeof(block_hdr))
#define BLOCK_STATE_FREE  0x1
#define BLOCK_STATE_PREV_FREE 0x2
#define BLOCK_SIZE_MASK   (~(uint32_t)(BLOCK_STATE_FREE | BLOCK_STATE_PREV_FREE))

/* State/Size accessors */
static inline uint32_t block_size(const block_hdr* block) {
    return block->size & BLOCK_SIZE_MASK;
}

static inline int block_is_free(const block_hdr* block) {
    return (block->size & BLOCK_STATE_FREE) != 0;
}

static inline int block_is_prev_free(const block_hdr* block) {
    return (block->size & BLOCK_STATE_PREV_FREE) != 0;
}

static inline void block_set_size(block_hdr* block, uint32_t size) {
    block->size = (block->size & ~BLOCK_SIZE_MASK) | (size & BLOCK_SIZE_MASK);
}

static inline void block_set_free(block_hdr* block) {
    block->size |= BLOCK_STATE_FREE;
}

static inline void block_set_used(block_hdr* block) {
    block->size &= ~BLOCK_STATE_FREE;
}

static inline void block_set_prev_free(block_hdr* block) {
    block->size |= BLOCK_STATE_PREV_FREE;
}

static inline void block_set_prev_used(block_hdr* block) {
    block->size &= ~BLOCK_STATE_PREV_FREE;
}

/* TLSF Control Structure */
typedef struct tlsf_ctrl_t {
    uint32_t fl_bitmap;
    uint32_t sl_bitmap[FL_INDEX_COUNT];
    block_hdr* matrix[FL_INDEX_COUNT][SL_INDEX_COUNT];
} tlsf_ctrl;

static tlsf_ctrl* control;

/* --- Internal Bit-Scanning (O(1)) --- */
static inline int tlsf_fls(uint32_t word) {
    return word ? (31 - __builtin_clz(word)) : -1;
}

static inline int tlsf_ffs(uint32_t word) {
    return word ? __builtin_ctz(word) : -1;
}

static inline void mapping_insert(uint32_t size, int* fl, int* sl) {
    if (size < (1 << FL_INDEX_SHIFT)) {
        *fl = 0;
        *sl = size / ((1 << FL_INDEX_SHIFT) / SL_INDEX_COUNT);
    } else {
        *fl = tlsf_fls(size);
        *sl = (size >> (*fl - SL_INDEX_LOG2)) ^ SL_INDEX_COUNT;
        *fl -= (FL_INDEX_SHIFT - 1);
    }
}

static inline void mapping_search(uint32_t size, int* fl, int* sl) {
    if (size >= (1 << FL_INDEX_SHIFT)) {
        uint32_t round = (1 << (tlsf_fls(size) - SL_INDEX_LOG2)) - 1;
        size += round;
    }
    mapping_insert(size, fl, sl);
}

/* --- Bin Operations --- */
static void insert_free_block(block_hdr* block, int fl, int sl) {
    block_hdr* current = control->matrix[fl][sl];
    block->next_free = current;
    block->prev_free = NULL;

    if (current) {
        current->prev_free = block;
    }
    control->matrix[fl][sl] = block;
    control->fl_bitmap |= (1 << fl);
    control->sl_bitmap[fl] |= (1 << sl);
}

static void remove_free_block(block_hdr* block, int fl, int sl) {
    if (block->next_free) {
        block->next_free->prev_free = block->prev_free;
    }
    if (block->prev_free) {
        block->prev_free->next_free = block->next_free;
    } else {
        control->matrix[fl][sl] = block->next_free;
        if (control->matrix[fl][sl] == NULL) {
            control->sl_bitmap[fl] &= ~(1 << sl);
            if (control->sl_bitmap[fl] == 0) {
                control->fl_bitmap &= ~(1 << fl);
            }
        }
    }
}

static block_hdr* search_suitable_block(int* fl, int* sl) {
    uint32_t sl_map = control->sl_bitmap[*fl] & (~0U << *sl);
    if (sl_map == 0) {
        uint32_t fl_map = control->fl_bitmap & (~0U << (*fl + 1));
        if (fl_map == 0) {
            return NULL;
        }
        *fl = tlsf_ffs(fl_map);
        sl_map = control->sl_bitmap[*fl];
    }
    *sl = tlsf_ffs(sl_map);
    return control->matrix[*fl][*sl];
}

/* --- Core API Endpoints --- */
void heap_init(void) {
    control = (tlsf_ctrl*)&HEAP_START;
    memset(control, 0, sizeof(tlsf_ctrl));

    block_hdr* initial_block = (block_hdr*)ALIGN_UP((uint32_t)&HEAP_START + sizeof(tlsf_ctrl));
    uint32_t heap_end = (uint32_t)&STACK_END;

    /* Calculate remaining size for usable block */
    uint32_t total_size = (heap_end - (uint32_t)initial_block) - BLOCK_HDR_SIZE;
    total_size = total_size & ~ALIGN_MASK;

    initial_block->prev_phys = NULL;
    block_set_size(initial_block, total_size);
    block_set_free(initial_block);
    block_set_prev_used(initial_block);

    /* Prevent overflow merge via sentinel */
    block_hdr* sentinel = (block_hdr*)((uint32_t)initial_block + BLOCK_HDR_SIZE + total_size);
    sentinel->prev_phys = initial_block;
    block_set_size(sentinel, 0);
    block_set_used(sentinel);
    block_set_prev_free(sentinel);

    int fl, sl;
    mapping_insert(total_size, &fl, &sl);
    insert_free_block(initial_block, fl, sl);
}

void *cell_alloc(const uint32_t size) {
    if (!is_handler_mode() && scheduler) {
        memory_request req = {
            .size = size,
            .ptr = NULL,
        };
        sv_call(SVC_MEMORY, &req);
        return req.ptr;
    }

    if (size == 0) return NULL;

    uint32_t req_size = ALIGN_UP(size);
    int fl = 0, sl = 0;

    mapping_search(req_size, &fl, &sl);
    block_hdr* block = search_suitable_block(&fl, &sl);

    if (!block) return NULL;

    remove_free_block(block, fl, sl);

    uint32_t block_sz = block_size(block);

    /* Split block if there's enough leftovers to build a secondary block */
    if (block_sz >= req_size + BLOCK_HDR_SIZE + ALIGN_SIZE) {
        block_hdr* split_block = (block_hdr*)((uint32_t)block + BLOCK_HDR_SIZE + req_size);
        split_block->prev_phys = block;

        uint32_t split_size = block_sz - req_size - BLOCK_HDR_SIZE;
        block_set_size(split_block, split_size);
        block_set_free(split_block);
        block_set_prev_used(split_block);

        block_hdr* next_phys = (block_hdr*)((uint32_t)split_block + BLOCK_HDR_SIZE + split_size);
        next_phys->prev_phys = split_block;
        block_set_prev_free(next_phys);

        int split_fl, split_sl;
        mapping_insert(split_size, &split_fl, &split_sl);
        insert_free_block(split_block, split_fl, split_sl);

        block_set_size(block, req_size);
    }

    block_set_used(block);

    block_hdr* next_phys = (block_hdr*)((uint32_t)block + BLOCK_HDR_SIZE + block_size(block));
    block_set_prev_used(next_phys);

    return (void*)((uint32_t)block + BLOCK_HDR_SIZE);
}

void cell_free(void* ptr) {
    if (!is_handler_mode() && scheduler) {
        memory_request req = {
            .size = 0,
            .ptr = ptr,
        };
        sv_call(SVC_MEMORY, &req);
        return;
    }

    if (!ptr) return;

    block_hdr* block = (block_hdr*)((uint32_t)ptr - BLOCK_HDR_SIZE);
    block_set_free(block);

    block_hdr* next_phys = (block_hdr*)((uint32_t)block + BLOCK_HDR_SIZE + block_size(block));
    block_set_prev_free(next_phys);

    /* Coalesce next physical neighbor */
    if (block_is_free(next_phys)) {
        int next_fl, next_sl;
        mapping_insert(block_size(next_phys), &next_fl, &next_sl);
        remove_free_block(next_phys, next_fl, next_sl);

        uint32_t new_size = block_size(block) + BLOCK_HDR_SIZE + block_size(next_phys);
        block_set_size(block, new_size);

        block_hdr* next_next = (block_hdr*)((uint32_t)block + BLOCK_HDR_SIZE + new_size);
        next_next->prev_phys = block;
    }

    /* Coalesce previous physical neighbor */
    if (block_is_prev_free(block)) {
        block_hdr* prev_phys = block->prev_phys;
        int prev_fl, prev_sl;
        mapping_insert(block_size(prev_phys), &prev_fl, &prev_sl);
        remove_free_block(prev_phys, prev_fl, prev_sl);

        uint32_t new_size = block_size(prev_phys) + BLOCK_HDR_SIZE + block_size(block);
        block_set_size(prev_phys, new_size);

        next_phys = (block_hdr*)((uint32_t)prev_phys + BLOCK_HDR_SIZE + new_size);
        next_phys->prev_phys = prev_phys;

        block = prev_phys;
    }

    int fl, sl;
    mapping_insert(block_size(block), &fl, &sl);
    insert_free_block(block, fl, sl);
}

void *cell_realloc(void* ptr, const uint32_t size) {
    if (!is_handler_mode() && scheduler) {
        memory_request req = {
            .size = size,
            .ptr = ptr,
        };
        sv_call(SVC_MEMORY, &req);
        return req.ptr;
    }

    if (!ptr) {
        return cell_alloc(size);
    }
    if (size == 0) {
        cell_free(ptr);
        return NULL;
    }

    block_hdr* block = (block_hdr*)((uint32_t)ptr - BLOCK_HDR_SIZE);
    uint32_t cur_size = block_size(block);
    uint32_t req_size = ALIGN_UP(size);

    if (cur_size >= req_size) {
        return ptr;
    }

    void* new_ptr = cell_alloc(size);
    if (new_ptr) {
        memcpy(new_ptr, ptr, cur_size);
        cell_free(ptr);
    }
    return new_ptr;
}