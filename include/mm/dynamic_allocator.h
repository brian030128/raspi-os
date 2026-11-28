#ifndef DYNAMIC_ALLOCATOR_H
#define DYNAMIC_ALLOCATOR_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "buddy.h"

// chunk sizes of the small-object pools; larger requests go to the buddy system
#define POOL_COUNT 9
static const uint16_t POOL_SIZES[POOL_COUNT] = {16, 32, 48, 64, 96, 128, 256, 512, 1024};

typedef struct free_chunk_t {
    struct free_chunk_t* next;
} free_chunk;

// header at the start of every page frame owned by a pool
typedef struct pool_page_t {
    struct pool_page_t* next;   // pool's list of pages with free chunks
    struct pool_page_t* prev;
    free_chunk* free_list;      // free chunks inside this page
    uint16_t pool;              // index into POOL_SIZES
    uint16_t used;              // chunks handed out
    uint16_t capacity;          // chunks in this page
} pool_page;

// chunks start after the header, 16-byte aligned
#define POOL_PAGE_HEADER ((sizeof(pool_page) + 15) & ~15UL)

void init_dynamic_allocator(void);
void* kmalloc(size_t size);
void kfree(void* ptr);

void test_dynamic_allocator(void);

#endif
