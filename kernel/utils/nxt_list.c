#include "nxt_list.h"
#include <stddef.h>

/* ========================================================= */
void nxt_list_init(nxt_list_t *list)
{
    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}

/* ========================================================= */
void nxt_list_push_back(nxt_list_t *list, nxt_list_node_t *node)
{
    node->next = NULL;
    node->prev = list->tail;

    if (list->tail)
        list->tail->next = node;
    else
        list->head = node;

    list->tail = node;
    list->size++;
}

/* ========================================================= */
void nxt_list_push_front(nxt_list_t *list, nxt_list_node_t *node)
{
    node->prev = NULL;
    node->next = list->head;

    if (list->head)
        list->head->prev = node;
    else
        list->tail = node;

    list->head = node;
    list->size++;
}

/* ========================================================= */
void nxt_list_insert_before(
        nxt_list_t *list,
        nxt_list_node_t *before,
        nxt_list_node_t *node)
{
    node->next = before;
    node->prev = before->prev;

    if(before->prev) {
        before->prev->next = node;
    }
    else {
        list->head = node;
    }
    before->prev = node;

    list->size++;
}

/* ========================================================= */
void nxt_list_remove(nxt_list_t *list, nxt_list_node_t *node)
{
    if (node->prev)
        node->prev->next = node->next;
    else
        list->head = node->next;

    if (node->next)
        node->next->prev = node->prev;
    else
        list->tail = node->prev;

    list->size--;
}

/* ========================================================= */
nxt_list_node_t* nxt_list_pop_front(nxt_list_t *list)
{
    if (!list->head)
        return NULL;

    nxt_list_node_t *node = list->head;
    nxt_list_remove(list, node);
    return node;
}

/* ========================================================= */
bool nxt_list_is_empty(const nxt_list_t *list)
{
    return list->size == 0;
}