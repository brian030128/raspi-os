#ifndef _BUDDY_H
#define _BUDDY_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "debug.h"
#include "types.h"

#define FRAME_SHIFT 12
#define FRAME_SIZE (1UL << FRAME_SHIFT)

// orders 0 ~ MAX_BLOCK_ORDER, i.e. blocks of 4KB ~ 1MB
#define MAX_BLOCK_ORDER 8
#define MAX_BLOCK_SIZE (FRAME_SIZE << MAX_BLOCK_ORDER)

// frame array values (spec: val >= 0 is the order of a block head)
#define BUDDY_PART  (-1) // <F>/<X>: frame belongs to a larger block, not a head
#define BUDDY_NONE  (-2) // frame not managed (reserved / outside usable memory)

// set to 0 to silence the allocator logs required by the lab demo
#ifndef MM_LOG
#define MM_LOG 1
#endif

#if MM_LOG
#define mm_log(...) do { printf("[mm] "); printf(__VA_ARGS__); printf("\n"); } while (0)
#else
#define mm_log(...) do { } while (0)
#endif

typedef struct buddy_node_t
{
    int8_t order;     // >= 0: head of a block with 2^order frames; BUDDY_PART / BUDDY_NONE otherwise
    uint8_t allocated;// only meaningful for heads
    uint8_t slab;     // 1 if this frame is owned by the dynamic allocator's pools
    struct buddy_node_t *next_free;
    struct buddy_node_t *prev_free;
} buddy_node;

extern buddy_node* free_buddy_lists[MAX_BLOCK_ORDER + 1];
extern buddy_node* buddy_array;
extern phys_addr_t buddy_base;
extern phys_addr_t buddy_total_size;

void init_buddy_system(phys_addr_t base, phys_addr_t size);

// returns NULL when out of memory
void* buddy_system_alloc(size_t size);
void buddy_system_free(void* addr);

// frame array entry for the frame containing addr, NULL if out of range
buddy_node* buddy_frame_of(const void* addr);

void print_state(void);

void TEST_BUDDY(void);

#endif
