/******************************************************************************
 * @file    nxt_list.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Intrusive doubly linked-list interface for kernel objects.
 *
 * @details
 * Provides allocation-free O(1) insertion, removal, front-pop, and emptiness
 * operations. Owners embed nxt_list_node_t members in their objects and manage
 * any container recovery separately.
 *
 * @note
 * The implementation performs no allocation, locking, membership tracking, or
 * argument validation. Callers provide serialization, normally with a kernel
 * critical section or an already serialized scheduler context.
 *
 * @warning
 * Passing NULL, inserting an already-linked node, removing a node from the
 * wrong list, or removing an unlinked node causes undefined behavior and may
 * corrupt links or underflow the list size.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_LIST_H
#define NXT_LIST_H

#include <stdint.h>
#include <stdbool.h>

/* =========================================================
 * Intrusive doubly linked list node
 * ========================================================= */
/** @brief Link fields embedded in an owning kernel object. */
typedef struct nxt_list_node {
    struct nxt_list_node *next; /**< Next node, or NULL at the tail. */
    struct nxt_list_node *prev; /**< Previous node, or NULL at the head. */
} nxt_list_node_t;

/* =========================================================
 * List head
 * ========================================================= */
/** @brief Head, tail, and element count for an intrusive list. */
typedef struct {
    nxt_list_node_t *head; /**< First node, or NULL when empty. */
    nxt_list_node_t *tail; /**< Last node, or NULL when empty. */
    uint32_t size; /**< Number of linked nodes according to list operations. */
} nxt_list_t;

/* =========================================================
 * API
 * ========================================================= */
/**
 * @brief Initialize or reset a list to empty.
 * @param[out] list List control block to reset.
 * @warning Existing nodes are not traversed or unlinked; resetting a populated
 * list abandons its membership while their link fields remain unchanged.
 */
void nxt_list_init(nxt_list_t *list);

/**
 * @brief Append an unlinked node at the tail.
 * @param[in,out] list Initialized destination list.
 * @param[in,out] node Node not currently linked in any list.
 * @post @p node becomes the tail and size is incremented.
 */
void nxt_list_push_back(nxt_list_t *list, nxt_list_node_t *node);

/**
 * @brief Insert an unlinked node at the head.
 * @param[in,out] list Initialized destination list.
 * @param[in,out] node Node not currently linked in any list.
 * @post @p node becomes the head and size is incremented.
 */
void nxt_list_push_front(nxt_list_t *list, nxt_list_node_t *node);

/**
 * @brief Insert an unlinked node immediately before an existing node.
 * @param[in,out] list Initialized destination list containing @p before.
 * @param[in,out] before Existing node that will follow @p node.
 * @param[in,out] node Node not currently linked in any list.
 * @post Head is updated when @p before was first; tail is unchanged.
 * @warning @p before is dereferenced without validation and must belong to
 * @p list.
 */
void nxt_list_insert_before( nxt_list_t *list, nxt_list_node_t *before, nxt_list_node_t *node);

/**
 * @brief Unlink a known member from a list.
 * @param[in,out] list List that currently contains @p node exactly once.
 * @param[in,out] node Member to unlink.
 * @post Neighbor links, head/tail, and size are updated.
 * @note node->next and node->prev are not cleared after removal.
 * @warning No membership or nonempty check is performed; invalid removal may
 * corrupt unrelated lists and decrement size below zero by unsigned wraparound.
 */
void nxt_list_remove(nxt_list_t *list, nxt_list_node_t *node);

/**
 * @brief Remove and return the current head node.
 * @param[in,out] list Initialized list.
 * @return Former head, or NULL when head is NULL.
 * @note The returned node retains its previous link values.
 */
nxt_list_node_t* nxt_list_pop_front(nxt_list_t *list);

/**
 * @brief Test emptiness using the stored size counter.
 * @param[in] list Initialized list.
 * @retval true size equals zero.
 * @retval false size is nonzero.
 * @warning The function does not cross-check head or tail consistency.
 */
bool nxt_list_is_empty(const nxt_list_t *list);

#endif

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
