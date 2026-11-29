#include "mm/buddy.h"
#include "mm/memblock.h"
#include "printf.h"
#include "debug.h"
#include "types.h"
#include "utils.h"

buddy_node* free_buddy_lists[MAX_BLOCK_ORDER + 1] = {NULL};
buddy_node* buddy_array;
phys_addr_t buddy_base;
phys_addr_t buddy_total_size;
static size_t buddy_count;

#define NFRAMES(order) (1UL << (order))

static inline size_t node_idx(const buddy_node* node){
    return (size_t)(node - buddy_array);
}

static inline phys_addr_t idx_to_addr(size_t idx){
    return buddy_base + idx * FRAME_SIZE;
}

/* ---------------- free lists: O(1) push / remove ---------------- */

static void push_free(buddy_node* node, int order){
    node->order = order;
    node->allocated = 0;
    node->prev_free = NULL;
    node->next_free = free_buddy_lists[order];
    if(node->next_free){
        node->next_free->prev_free = node;
    }
    free_buddy_lists[order] = node;
}

static void remove_free(buddy_node* node){
    if(node->prev_free){
        node->prev_free->next_free = node->next_free;
    } else {
        free_buddy_lists[node->order] = node->next_free;
    }
    if(node->next_free){
        node->next_free->prev_free = node->prev_free;
    }
    node->next_free = NULL;
    node->prev_free = NULL;
}

static inline bool is_free_head(size_t idx, int order){
    if(idx >= buddy_count){
        return false;
    }
    buddy_node* n = &buddy_array[idx];
    return n->order == order && !n->allocated;
}

/* ---------------- init ---------------- */

// hand [base, base+size) to the buddy system as maximal aligned blocks
static void init_free_zone(phys_addr_t base, phys_addr_t size){
    phys_addr_t start = ALIGN(base, FRAME_SIZE);               // round up
    phys_addr_t end = (base + size) & ~(FRAME_SIZE - 1);       // round down
    if(end <= start){
        return;
    }
    size_t idx = (start - buddy_base) / FRAME_SIZE;
    size_t end_idx = (end - buddy_base) / FRAME_SIZE;
    if(end_idx > buddy_count){
        end_idx = buddy_count;
    }
    mm_log("buddy: free zone [0x%lx, 0x%lx) frames %lu ~ %lu", start, end, idx, end_idx);

    while(idx < end_idx){
        int order = MAX_BLOCK_ORDER;
        while(order > 0 && ((idx & (NFRAMES(order) - 1)) || idx + NFRAMES(order) > end_idx)){
            order--;
        }
        for(size_t i = 1; i < NFRAMES(order); i++){
            buddy_array[idx + i].order = BUDDY_PART;
        }
        push_free(&buddy_array[idx], order);
        idx += NFRAMES(order);
    }
}

void init_buddy_system(phys_addr_t base, phys_addr_t size){
    buddy_base = base;
    buddy_total_size = size;
    buddy_count = size / FRAME_SIZE;
    // the startup allocator reserves the frame array itself
    buddy_array = (buddy_node*) memblock_alloc(buddy_count * sizeof(buddy_node), FRAME_SIZE);
    if(buddy_array == NULL){
        PANIC("cannot allocate buddy frame array");
    }
    mm_log("buddy: %lu frames, base 0x%lx, frame array at 0x%lx (%lu bytes)",
           buddy_count, buddy_base, (phys_addr_t) buddy_array, buddy_count * sizeof(buddy_node));

    // everything starts unmanaged; only free zones become allocable
    for(size_t i = 0; i < buddy_count; i++){
        buddy_array[i].order = BUDDY_NONE;
        buddy_array[i].allocated = 1;
        buddy_array[i].slab = 0;
        buddy_array[i].next_free = NULL;
        buddy_array[i].prev_free = NULL;
    }

    phys_addr_t zone_size;
    phys_addr_t zone = find_next_free_zone(base, &zone_size);
    for(; zone != INVALID_PA; zone = find_next_free_zone(zone + zone_size, &zone_size)){
        init_free_zone(zone, zone_size);
    }
}

/* ---------------- alloc / free ---------------- */

static int size_to_order(size_t size){
    int order = 0;
    while(order <= MAX_BLOCK_ORDER && (FRAME_SIZE << order) < size){
        order++;
    }
    return order; // MAX_BLOCK_ORDER + 1 means too large
}

void* buddy_system_alloc(size_t size){
    int want = size_to_order(size);
    if(want > MAX_BLOCK_ORDER){
        mm_log("buddy: request 0x%lx bytes exceeds max block size 0x%lx", size, MAX_BLOCK_SIZE);
        return NULL;
    }

    int order = want;
    while(order <= MAX_BLOCK_ORDER && free_buddy_lists[order] == NULL){
        order++;
    }
    if(order > MAX_BLOCK_ORDER){
        mm_log("buddy: out of memory for order %d", want);
        return NULL;
    }

    buddy_node* node = free_buddy_lists[order];
    size_t idx = node_idx(node);
    remove_free(node);

    // release redundant halves until the block matches the request
    while(order > want){
        order--;
        size_t upper = idx + NFRAMES(order);
        push_free(&buddy_array[upper], order);
        mm_log("buddy: release redundant block idx %lu (0x%lx) order %d",
               upper, idx_to_addr(upper), order);
    }

    node->order = order;
    node->allocated = 1;
    mm_log("buddy: allocate idx %lu (0x%lx) order %d (%lu frames)",
           idx, idx_to_addr(idx), order, NFRAMES(order));
    return (void*) idx_to_addr(idx);
}

void buddy_system_free(void* addr){
    buddy_node* node = buddy_frame_of(addr);
    if(node == NULL || ((phys_addr_t) addr & (FRAME_SIZE - 1))){
        PANIC("buddy: free of invalid address 0x%lx", (phys_addr_t) addr);
    }
    if(node->order < 0 || !node->allocated){
        PANIC("buddy: free of non-allocated block 0x%lx", (phys_addr_t) addr);
    }

    size_t idx = node_idx(node);
    int order = node->order;
    mm_log("buddy: free idx %lu (0x%lx) order %d", idx, (phys_addr_t) addr, order);
    node->allocated = 0;
    node->slab = 0;

    // merge with free buddies of the same order, iteratively
    while(order < MAX_BLOCK_ORDER){
        size_t buddy = idx ^ NFRAMES(order);
        if(!is_free_head(buddy, order)){
            break;
        }
        remove_free(&buddy_array[buddy]);
        size_t lower = buddy < idx ? buddy : idx;
        size_t upper = buddy < idx ? idx : buddy;
        buddy_array[upper].order = BUDDY_PART;
        mm_log("buddy: merge idx %lu + idx %lu -> idx %lu order %d", lower, upper, lower, order + 1);
        idx = lower;
        order++;
    }
    push_free(&buddy_array[idx], order);
}

buddy_node* buddy_frame_of(const void* addr){
    phys_addr_t a = (phys_addr_t) addr;
    if(a < buddy_base || a >= buddy_base + buddy_count * FRAME_SIZE){
        return NULL;
    }
    return &buddy_array[(a - buddy_base) / FRAME_SIZE];
}

/* ---------------- debug ---------------- */

void print_state(void){
    printf("buddy free lists:\n");
    for(int i = 0; i <= MAX_BLOCK_ORDER; i++){
        int n = 0;
        for(buddy_node* p = free_buddy_lists[i]; p; p = p->next_free){
            n++;
        }
        printf("  order %d (%lu KB): %d blocks\n", i, (FRAME_SIZE << i) / 1024, n);
    }
}

static int count_free(int order){
    int n = 0;
    for(buddy_node* p = free_buddy_lists[order]; p; p = p->next_free){
        n++;
    }
    return n;
}

void TEST_BUDDY(void){
    printf("==== buddy test ====\n");
    int before[MAX_BLOCK_ORDER + 1];
    for(int i = 0; i <= MAX_BLOCK_ORDER; i++){
        before[i] = count_free(i);
    }

    // drain order-0 and order-1 lists so later requests must split larger blocks
    static void* small[64];
    int n_small = 0;
    while(n_small < 64 && (free_buddy_lists[0] || free_buddy_lists[1])){
        small[n_small++] = buddy_system_alloc(FRAME_SIZE);
    }

    void* a = buddy_system_alloc(FRAME_SIZE);       // forces a split
    void* b = buddy_system_alloc(FRAME_SIZE);       // the buddy of a
    void* c = buddy_system_alloc(FRAME_SIZE * 3);   // rounds up to 4 frames
    void* d = buddy_system_alloc(MAX_BLOCK_SIZE);   // a whole max block
    ASSERT(a && b && c && d, "buddy test allocation failed\n");
    ASSERT(((phys_addr_t) a ^ (phys_addr_t) b) == FRAME_SIZE, "a and b should be buddies\n");
    *(volatile uint64_t*) a = 0xdeadbeef;
    *(volatile uint64_t*) d = 0xcafebabe;

    buddy_system_free(a);
    buddy_system_free(c);
    buddy_system_free(b);  // merges with a, then upward
    buddy_system_free(d);
    for(int i = n_small - 1; i >= 0; i--){
        buddy_system_free(small[i]);
    }

    bool ok = true;
    for(int i = 0; i <= MAX_BLOCK_ORDER; i++){
        if(count_free(i) != before[i]){
            printf("order %d: %d free blocks before, %d after\n", i, before[i], count_free(i));
            ok = false;
        }
    }
    printf(ok ? "==== buddy test passed ====\n" : "==== buddy test FAILED ====\n");
}
