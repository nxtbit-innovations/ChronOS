#include "nxt_list.h"
#include <stddef.h>

/* ========================================================= */
void nxt_list_init(nxt_list_t *list)
{
    if (list == NULL)
        return;

    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}

/* ========================================================= */
void nxt_list_push_back(nxt_list_t *list, nxt_list_node_t *node)
{
    if (list == NULL || node == NULL || node->owner != NULL)
        return;

    node->next = NULL;
    node->prev = list->tail;
    node->owner = list;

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
    if (list == NULL || node == NULL || node->owner != NULL)
        return;

    node->prev = NULL;
    node->next = list->head;
    node->owner = list;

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
    if (list == NULL || before == NULL || node == NULL ||
        before->owner != list || node->owner != NULL)
        return;

    node->next = before;
    node->prev = before->prev;
    node->owner = list;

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
    if (list == NULL || node == NULL || node->owner != list ||
        list->size == 0U)
        return;

    if (node->prev)
        node->prev->next = node->next;
    else
        list->head = node->next;

    if (node->next)
        node->next->prev = node->prev;
    else
        list->tail = node->prev;

    list->size--;
    node->next = NULL;
    node->prev = NULL;
    node->owner = NULL;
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
    return list == NULL || list->size == 0U;
}