#ifndef _LIST_H
#define _LIST_H

struct list_head { struct list_head *next, *prev; };

#define INIT_LIST_HEAD(h) \
    (h->next = h->prev = h)

#define container_of(ptr, type, member) \
    ((type *)((char *)(ptr) - offsetof(type, member)))

#define list_entry(ptr, type, member) container_of(ptr, type, member)


static inline void __list_add(struct list_head *new,
                              struct list_head *prev,
                              struct list_head *next)
{
    next->prev = new;    // 1. right neighbour points back to new
    new->next  = next;   // 2. new points forward to right neighbour
    new->prev  = prev;   // 3. new points back to left neighbour
    prev->next = new;    // 4. left neighbour points forward to new
}


#define list_add(new, head) \
    __list_add(new, head, head->next)

#define list_add_tail(new, head) \
   __list_add(new, head->prev, head)

#define list_del(e) \
    e->prev->next = e->next; e->next->prev = e->prev;

#define list_empty(h) \
    (h->next == h)


#endif