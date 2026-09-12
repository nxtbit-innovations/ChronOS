#ifndef NXT_LIST_H
#define NXT_LIST_H

#include <stdint.h>
#include <stdbool.h>

typedef struct nxt_list nxt_list_t;

/* =========================================================
 * Intrusive doubly linked list node
 * ========================================================= */
typedef struct nxt_list_node {
    struct nxt_list_node *next;
    struct nxt_list_node *prev;
    nxt_list_t *owner;
} nxt_list_node_t;

/* =========================================================
 * List head
 * ========================================================= */
struct nxt_list {
    nxt_list_node_t *head;
    nxt_list_node_t *tail;
    uint32_t size;
};

/* =========================================================
 * API
 * ========================================================= */
void nxt_list_init(nxt_list_t *list);

void nxt_list_push_back(nxt_list_t *list, nxt_list_node_t *node);
void nxt_list_push_front(nxt_list_t *list, nxt_list_node_t *node);
void nxt_list_insert_before( nxt_list_t *list, nxt_list_node_t *before, nxt_list_node_t *node);
void nxt_list_remove(nxt_list_t *list, nxt_list_node_t *node);

nxt_list_node_t* nxt_list_pop_front(nxt_list_t *list);

bool nxt_list_is_empty(const nxt_list_t *list);

#endif