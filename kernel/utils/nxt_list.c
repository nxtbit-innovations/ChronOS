/******************************************************************************
 * @file    nxt_list.c
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Intrusive doubly linked-list implementation.
 *
 * @details
 * Implements constant-time list mutation by directly rewriting embedded node
 * links and maintaining head, tail, and a 32-bit size counter.
 *
 * @note
 * Removed nodes intentionally retain their link fields. Insertion overwrites
 * the fields needed for their new position.
 *
 * @warning
 * All functions trust their pointer and membership preconditions and provide no
 * synchronization. Callers must serialize shared-list access.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_list.h"
#include <stddef.h>

/* Reset only the control block; any formerly linked nodes remain untouched. */
void nxt_list_init(nxt_list_t *list)
{
    if (list == NULL)
        return;

    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}

/* Link after the old tail, with a separate empty-list path. */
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

/* Link before the old head, with a separate empty-list path. */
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

/* Splice before a trusted member without searching for list ownership. */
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

/* Repair neighbors and endpoints using the member's existing links. */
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

/* Delegate unlinking so endpoint and size updates stay identical to remove. */
nxt_list_node_t* nxt_list_pop_front(nxt_list_t *list)
{
    if (!list->head)
        return NULL;

    nxt_list_node_t *node = list->head;
    nxt_list_remove(list, node);
    return node;
}

/* Size is authoritative; link consistency is not inspected. */
bool nxt_list_is_empty(const nxt_list_t *list)
{
    return list == NULL || list->size == 0U;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
