#ifndef _LIST_H
#define _LIST_H

/*
 * Intrusive circular doubly linked list (Linux-style).
 *
 * Embed a `struct list_head` in your struct and link through it:
 *
 *     struct task {
 *         ...
 *         struct list_head node;
 *     };
 *
 *     static LIST_HEAD(run_queue);
 *     list_add_tail(&t->node, &run_queue);
 *     list_for_each_entry(t, &run_queue, node) { ... }
 *
 * The head is a sentinel: an empty list is a head pointing to itself, so
 * no operation ever has to special-case NULL. These functions do no
 * locking. Callers protect shared lists themselves, for example by
 * masking IRQs.
 */

#include <stddef.h>
#include <stdbool.h>

#ifndef container_of
/* Recover the containing struct from a pointer to one of its members. */
#define container_of(ptr, type, member) \
    ((type *)((char *)(ptr) - offsetof(type, member)))
#endif

struct list_head {
    struct list_head *next, *prev;
};

#define LIST_HEAD_INIT(name) { &(name), &(name) }
#define LIST_HEAD(name) struct list_head name = LIST_HEAD_INIT(name)

static inline void INIT_LIST_HEAD(struct list_head *list)
{
    list->next = list;
    list->prev = list;
}

/* Insert `entry` between two known consecutive nodes. */
static inline void __list_add(struct list_head *entry,
                              struct list_head *prev,
                              struct list_head *next)
{
    next->prev = entry;
    entry->next = next;
    entry->prev = prev;
    prev->next = entry;
}

/* Insert right after `head` (stack / LIFO). */
static inline void list_add(struct list_head *entry, struct list_head *head)
{
    __list_add(entry, head, head->next);
}

/* Insert right before `head`, i.e. at the tail (queue / FIFO). */
static inline void list_add_tail(struct list_head *entry, struct list_head *head)
{
    __list_add(entry, head->prev, head);
}

/* Join `prev` and `next` directly, dropping whatever was between them. */
static inline void __list_del(struct list_head *prev, struct list_head *next)
{
    next->prev = prev;
    prev->next = next;
}

/*
 * Unlink `entry`. Its pointers are set to NULL so that a use-after-unlink
 * faults immediately instead of silently corrupting the list.
 */
static inline void list_del(struct list_head *entry)
{
    __list_del(entry->prev, entry->next);
    entry->next = NULL;
    entry->prev = NULL;
}

/* Unlink `entry` and reinitialise it as an empty list (safe to re-add or re-del). */
static inline void list_del_init(struct list_head *entry)
{
    __list_del(entry->prev, entry->next);
    INIT_LIST_HEAD(entry);
}

/* Move `entry` from whatever list it is on to the front of `head`. */
static inline void list_move(struct list_head *entry, struct list_head *head)
{
    __list_del(entry->prev, entry->next);
    list_add(entry, head);
}

/* Move `entry` from whatever list it is on to the tail of `head`. */
static inline void list_move_tail(struct list_head *entry, struct list_head *head)
{
    __list_del(entry->prev, entry->next);
    list_add_tail(entry, head);
}

static inline bool list_empty(const struct list_head *head)
{
    return head->next == head;
}

static inline bool list_is_singular(const struct list_head *head)
{
    return !list_empty(head) && head->next == head->prev;
}

static inline bool list_is_first(const struct list_head *entry,
                                 const struct list_head *head)
{
    return entry->prev == head;
}

static inline bool list_is_last(const struct list_head *entry,
                                const struct list_head *head)
{
    return entry->next == head;
}

/* Move the first entry to the tail: one round-robin step. */
static inline void list_rotate_left(struct list_head *head)
{
    if (!list_empty(head))
        list_move_tail(head->next, head);
}

/* ---- entry accessors ---------------------------------------------------- */

#define list_entry(ptr, type, member) container_of(ptr, type, member)

/* The list must not be empty. */
#define list_first_entry(head, type, member) \
    list_entry((head)->next, type, member)

/* The list must not be empty. */
#define list_last_entry(head, type, member) \
    list_entry((head)->prev, type, member)

/* First entry, or NULL if the list is empty. */
#define list_first_entry_or_null(head, type, member) \
    (list_empty(head) ? NULL : list_first_entry(head, type, member))

#define list_next_entry(pos, member) \
    list_entry((pos)->member.next, __typeof__(*(pos)), member)

#define list_prev_entry(pos, member) \
    list_entry((pos)->member.prev, __typeof__(*(pos)), member)

/* True when `pos` has walked back around to the sentinel head. */
#define list_entry_is_head(pos, head, member) \
    (&(pos)->member == (head))

/* ---- iteration ---------------------------------------------------------- */

/* Iterate over raw nodes. Do not remove `pos` inside the loop. */
#define list_for_each(pos, head) \
    for ((pos) = (head)->next; (pos) != (head); (pos) = (pos)->next)

/* Iterate over raw nodes. `n` is scratch, so removing `pos` is safe. */
#define list_for_each_safe(pos, n, head) \
    for ((pos) = (head)->next, (n) = (pos)->next; \
         (pos) != (head); \
         (pos) = (n), (n) = (pos)->next)

/* Iterate over entries. Do not remove `pos` inside the loop. */
#define list_for_each_entry(pos, head, member) \
    for ((pos) = list_first_entry(head, __typeof__(*(pos)), member); \
         !list_entry_is_head(pos, head, member); \
         (pos) = list_next_entry(pos, member))

/*
 * Iterate over entries. `n` is scratch, so removing or freeing `pos` is
 * safe (e.g. reaping zombies).
 */
#define list_for_each_entry_safe(pos, n, head, member) \
    for ((pos) = list_first_entry(head, __typeof__(*(pos)), member), \
         (n) = list_next_entry(pos, member); \
         !list_entry_is_head(pos, head, member); \
         (pos) = (n), (n) = list_next_entry(n, member))

#endif /* _LIST_H */
