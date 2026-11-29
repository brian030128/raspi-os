#include "mm/dynamic_allocator.h"
#include "mm/buddy.h"
#include "mm/memblock.h"
#include "printf.h"
#include "strings.h"

// pages of each pool that still have at least one free chunk
static pool_page* partial_pages[POOL_COUNT];

void init_dynamic_allocator(void){
    // span every memory region; frames in holes between them stay unmanaged
    phys_addr_t start = get_memory_start();
    init_buddy_system(start, get_memory_end() - start);
    for(int i = 0; i < POOL_COUNT; i++){
        partial_pages[i] = NULL;
    }
}

static int size_to_pool(size_t size){
    for(int i = 0; i < POOL_COUNT; i++){
        if(size <= POOL_SIZES[i]){
            return i;
        }
    }
    return -1;
}

static void list_push(int pool, pool_page* p){
    p->prev = NULL;
    p->next = partial_pages[pool];
    if(p->next){
        p->next->prev = p;
    }
    partial_pages[pool] = p;
}

static void list_remove(int pool, pool_page* p){
    if(p->prev){
        p->prev->next = p->next;
    } else {
        partial_pages[pool] = p->next;
    }
    if(p->next){
        p->next->prev = p->prev;
    }
    p->next = p->prev = NULL;
}

// take a page frame from the buddy system and cut it into chunk slots
static pool_page* new_pool_page(int pool){
    pool_page* p = (pool_page*) buddy_system_alloc(FRAME_SIZE);
    if(p == NULL){
        return NULL;
    }
    buddy_frame_of(p)->slab = 1;

    size_t chunk = POOL_SIZES[pool];
    p->pool = pool;
    p->used = 0;
    p->capacity = (FRAME_SIZE - POOL_PAGE_HEADER) / chunk;
    p->free_list = NULL;
    // build the free list back to front so chunks are handed out in address order
    for(int i = p->capacity - 1; i >= 0; i--){
        free_chunk* c = (free_chunk*)((uintptr_t) p + POOL_PAGE_HEADER + i * chunk);
        c->next = p->free_list;
        p->free_list = c;
    }
    list_push(pool, p);
    mm_log("kmalloc: new page 0x%lx for pool %lu bytes (%u chunks)",
           (phys_addr_t) p, chunk, p->capacity);
    return p;
}

void* kmalloc(size_t size){
    if(size == 0){
        return NULL;
    }
    int pool = size_to_pool(size);
    if(pool < 0){
        // large request: whole page frames straight from the buddy system
        void* ptr = buddy_system_alloc(size);
        mm_log("kmalloc: %lu bytes -> 0x%lx (page allocator)", size, (phys_addr_t) ptr);
        return ptr;
    }

    pool_page* p = partial_pages[pool];
    if(p == NULL){
        p = new_pool_page(pool);
        if(p == NULL){
            mm_log("kmalloc: out of memory for %lu bytes", size);
            return NULL;
        }
    }

    free_chunk* c = p->free_list;
    p->free_list = c->next;
    p->used++;
    if(p->free_list == NULL){
        list_remove(pool, p); // page is full
    }
    // callers such as of.c rely on zeroed memory
    memset(c, 0, POOL_SIZES[pool]);
    mm_log("kmalloc: %lu bytes -> 0x%lx (pool %u, page 0x%lx %u/%u used)",
           size, (phys_addr_t) c, POOL_SIZES[pool], (phys_addr_t) p, p->used, p->capacity);
    return c;
}

void kfree(void* ptr){
    if(ptr == NULL){
        return;
    }
    buddy_node* frame = buddy_frame_of(ptr);
    if(frame == NULL){
        PANIC("kfree: 0x%lx is outside managed memory", (phys_addr_t) ptr);
    }

    if(!frame->slab){
        // came from the page allocator
        mm_log("kfree: 0x%lx (page allocator)", (phys_addr_t) ptr);
        buddy_system_free(ptr);
        return;
    }

    // chunks share the page's address prefix: the header is at the page start
    pool_page* p = (pool_page*)((uintptr_t) ptr & ~(FRAME_SIZE - 1));
    int pool = p->pool;
    uintptr_t offset = (uintptr_t) ptr - (uintptr_t) p - POOL_PAGE_HEADER;
    if((uintptr_t) ptr < (uintptr_t) p + POOL_PAGE_HEADER || offset % POOL_SIZES[pool] != 0){
        PANIC("kfree: 0x%lx is not a chunk start", (phys_addr_t) ptr);
    }

    bool was_full = (p->free_list == NULL);
    free_chunk* c = (free_chunk*) ptr;
    c->next = p->free_list;
    p->free_list = c;
    p->used--;
    mm_log("kfree: 0x%lx (pool %u, page 0x%lx %u/%u used)",
           (phys_addr_t) ptr, POOL_SIZES[pool], (phys_addr_t) p, p->used, p->capacity);

    if(was_full){
        list_push(pool, p);
    }
    if(p->used == 0){
        list_remove(pool, p);
        mm_log("kfree: pool page 0x%lx empty, returning it to the page allocator", (phys_addr_t) p);
        buddy_system_free(p);
    }
}

void test_dynamic_allocator(void){
    printf("==== dynamic allocator test ====\n");
    static const size_t sizes[] = {1, 16, 17, 40, 64, 100, 200, 500, 1000, 1025, 5000, 20000};
    const int n = sizeof(sizes) / sizeof(sizes[0]);
    void* ptrs[sizeof(sizes) / sizeof(sizes[0])];
    bool ok = true;

    for(int i = 0; i < n; i++){
        ptrs[i] = kmalloc(sizes[i]);
        if(ptrs[i] == NULL){
            printf("kmalloc(%lu) failed\n", sizes[i]);
            ok = false;
            continue;
        }
        uint8_t* b = ptrs[i];
        for(size_t k = 0; k < sizes[i]; k++){
            b[k] = (uint8_t) i;
        }
    }
    // fill a pool page past capacity to exercise page growth
    static void* many[300];
    for(int i = 0; i < 300; i++){
        many[i] = kmalloc(16);
        *(uint64_t*) many[i] = i;
    }
    for(int i = 0; i < n; i++){
        uint8_t* b = ptrs[i];
        for(size_t k = 0; b && k < sizes[i]; k++){
            if(b[k] != (uint8_t) i){
                printf("corruption in kmalloc(%lu) at byte %lu\n", sizes[i], k);
                ok = false;
                break;
            }
        }
    }
    for(int i = 0; i < 300; i++){
        if(*(uint64_t*) many[i] != (uint64_t) i){
            printf("corruption in 16-byte chunk %d\n", i);
            ok = false;
        }
    }
    for(int i = 0; i < 300; i++){
        kfree(many[i]);
    }
    for(int i = 0; i < n; i++){
        kfree(ptrs[i]);
    }
    for(int i = 0; i < POOL_COUNT; i++){
        if(partial_pages[i] != NULL){
            printf("pool %u still holds pages after freeing everything\n", POOL_SIZES[i]);
            ok = false;
        }
    }
    printf(ok ? "==== dynamic allocator test passed ====\n" : "==== dynamic allocator test FAILED ====\n");
}
