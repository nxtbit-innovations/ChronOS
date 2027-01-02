/******************************************************************************
 * @file    nxt_mempool.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Implements the fixed-size free-list memory pool.
 *
 * @details
 * Builds an intrusive singly linked list across caller-provided blocks. A free
 * block's first machine pointer is allocator metadata; allocated blocks expose
 * their complete configured contents to the caller.
 *
 * @note
 * Allocation pops and free pushes at the list head. Timeout and waiter fields
 * are present in the interface but are not used by this implementation.
 *
 * @warning
 * Free-list mutation uses a kernel critical section. Free checks for duplicate
 * blocks by scanning the free list, so its cost depends on pool capacity.
 * The caller supplies storage for the full aligned block geometry.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_mempool.h"
#include "nxt_kernel.h"
#include "nxt_trace_internal.h"

#include <string.h>

/*==============================================================================
 * Internal Free Block
 *============================================================================*/

/** @brief Free-list link overlaid on the beginning of each free block. */
typedef struct nxt_mempool_node
{
    struct nxt_mempool_node *next; /**< Next free block, or NULL at the tail. */

} nxt_mempool_node_t;

_Static_assert(NXT_MEMPOOL_ALIGNMENT != 0U &&
    (NXT_MEMPOOL_ALIGNMENT & (NXT_MEMPOOL_ALIGNMENT - 1U)) == 0U &&
    NXT_MEMPOOL_ALIGNMENT >= _Alignof(nxt_mempool_node_t),
    "Memory pool alignment must be a power of two suitable for its free-list node");

/*==============================================================================
 * Internal Helpers
 *============================================================================*/

/**
 * @brief Rounds a requested block size up to NXT_MEMPOOL_ALIGNMENT.
 * @param[in] size Requested size in bytes.
 * @return Aligned size calculated with a power-of-two mask.
 * @warning Overflow and alignment validity are not checked.
 */
static uint32_t
nxt_mempool_align_size(
    uint32_t size)
{
    return (size + (NXT_MEMPOOL_ALIGNMENT - 1U)) &
           ~(NXT_MEMPOOL_ALIGNMENT - 1U);
}

/**
 * @brief Checks whether an address lies on a configured pool block boundary.
 * @param[in] pool Pool geometry and backing address.
 * @param[in] block Candidate block address.
 * @retval true Address is within the computed region on a block boundary.
 * @retval false Address is outside the region or lies within a block.
 * @warning The helper assumes valid nonzero pool geometry and does not detect
 *          arithmetic overflow or whether the block is already free.
 */
static bool
nxt_mempool_block_valid(
    const nxt_mempool_t *pool,
    const void *block)
{
    uintptr_t start;
    uintptr_t end;
    uintptr_t addr;

    start = (uintptr_t)pool->memory;

    end = start +
          (pool->config.block_count *
           pool->config.block_size);

    addr = (uintptr_t)block;

    if ((addr < start) || (addr >= end))
    {
        return false;
    }

    if (((addr - start) % pool->config.block_size) != 0U)
    {
        return false;
    }

    return true;
}

/*==============================================================================
 * Create
 *============================================================================*/

/* Reinitialize the object, build in-band links, and register the pool. */
nxt_kernel_status_t
__nxt_internal_mempool_create(
    nxt_mempool_t *pool,
    void *memory,
    uint32_t block_count,
    uint32_t block_size)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    uint32_t i;
    nxt_kernel_status_t status;

    nxt_mempool_node_t *node;

    if ((pool == NULL) ||
        (memory == NULL) ||
        (block_count == 0U) ||
        (block_size == 0U))
    {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    if (nxt_object_is_registered(&pool->obj_header)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BUSY;
    }

    if (block_size > UINT32_MAX - (NXT_MEMPOOL_ALIGNMENT - 1U) ||
        (uintptr_t)memory % NXT_MEMPOOL_ALIGNMENT != 0U) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_INVALID_PARAM;
    }

    block_size = nxt_mempool_align_size(block_size);
    if (block_size < sizeof(nxt_mempool_node_t) ||
        block_count > UINT32_MAX / block_size ||
        (uintptr_t)memory > UINTPTR_MAX - block_count * block_size) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_INVALID_PARAM;
    }

    memset(pool, 0, sizeof(nxt_mempool_t));

    nxt_object_init(
        &pool->obj_header,
        NXT_OBJECT_MEMORY_POOL,
        NXT_PRIV_KERNEL,
        NXT_PERM_NONE,
        NXT_OBJECT_FLAG_KERNEL | NXT_OBJECT_FLAG_STATIC );

    pool->memory = memory;

    pool->config.block_size  = block_size;
    pool->config.block_count = block_count;

    pool->stats.free_blocks = block_count;

    nxt_list_init(&pool->wait_list);

    pool->free_list = memory;

    node = (nxt_mempool_node_t *)memory;

    for (i = 0; i < (block_count - 1U); i++)
    {
        node->next =
            (nxt_mempool_node_t *)
            ((uint8_t *)node + block_size);

        node = node->next;
    }

    node->next = NULL;

    status = nxt_object_register(&pool->obj_header);
    if (status != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    nxt_kernel_exit_critical(irq_state);
    NXTRACE_EVENT_OBJECT(
        NXT_TRACE_EVENT_MEMPOOL_CREATE,
        &pool->obj_header);
    return NXT_KERNEL_OK;
}

/*==============================================================================
 * Destroy
 *============================================================================*/

/* Destroy the pool only after all blocks have been returned. */
nxt_kernel_status_t
__nxt_internal_mempool_destroy(
    nxt_mempool_t *pool)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    nxt_object_header_t trace_object;
    nxt_kernel_status_t status;

    if (pool == NULL)
    {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    if (!nxt_object_is_registered(&pool->obj_header)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BAD_OBJECT;
    }

    if (pool->stats.used_blocks != 0U) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BUSY;
    }

    trace_object = pool->obj_header;
    status = nxt_object_destroy(&pool->obj_header);
    nxt_kernel_exit_critical(irq_state);
    NXTRACE_OBJECT_SUCCESS(
        status,
        NXT_TRACE_EVENT_MEMPOOL_DESTROY,
        &trace_object);
    return status;
}

/*==============================================================================
 * Allocate
 *============================================================================*/

/* Require an immediate request and pop one node from the free-list head. */
nxt_kernel_status_t
__nxt_internal_mempool_alloc(
    nxt_mempool_t *pool,
    void **block,
    uint32_t timeout)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    nxt_mempool_node_t *node;

    if (timeout != NXT_NO_WAIT) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_UNSUPPORTED_OP;
    }

    if ((pool == NULL) ||
        (block == NULL)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    if (!nxt_object_is_registered(&pool->obj_header)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BAD_OBJECT;
    }

    if (pool->free_list == NULL) {
        pool->stats.allocation_failures++;

        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_MEM_FAIL;
    }

    node = (nxt_mempool_node_t *)pool->free_list;

    pool->free_list = node->next;

    *block = node;

    pool->stats.free_blocks--;

    pool->stats.used_blocks++;

    pool->stats.allocation_count++;

    if (pool->stats.used_blocks >
        pool->stats.peak_used_blocks)
    {
        pool->stats.peak_used_blocks =
            pool->stats.used_blocks;
    }

    nxt_kernel_exit_critical(irq_state);
    NXTRACE_EVENT_OBJECT(
        NXT_TRACE_EVENT_MEMPOOL_ALLOC,
        &pool->obj_header);
    return NXT_KERNEL_OK;
}

/*==============================================================================
 * Free
 *============================================================================*/

/* Validate only address geometry, then push the block onto the free list. */
nxt_kernel_status_t
__nxt_internal_mempool_free(
    nxt_mempool_t *pool,
    void *block)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    nxt_mempool_node_t *node;

    if ((pool == NULL) ||
        (block == NULL))
    {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    if (!nxt_object_is_registered(&pool->obj_header)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BAD_OBJECT;
    }

    if (!nxt_mempool_block_valid(pool, block))
    {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_INVALID_PARAM;
    }

    /* A free block may appear at most once in the list. */
    for (const nxt_mempool_node_t *free_block = pool->free_list;
         free_block != NULL;
         free_block = free_block->next) {
        if (free_block == block) {
            nxt_kernel_exit_critical(irq_state);
            return NXT_KERNEL_INVALID_PARAM;
        }
    }

    node = (nxt_mempool_node_t *)block;

    node->next =
        (nxt_mempool_node_t *)pool->free_list;

    pool->free_list = node;

    pool->stats.free_blocks++;

    pool->stats.used_blocks--;

    pool->stats.free_count++;

    nxt_kernel_exit_critical(irq_state);
    NXTRACE_EVENT_OBJECT(
        NXT_TRACE_EVENT_MEMPOOL_FREE,
        &pool->obj_header);
    return NXT_KERNEL_OK;
}

/*==============================================================================
 * Reset
 *============================================================================*/

/* Recreate the pool in place using its existing storage and geometry. */
nxt_kernel_status_t
__nxt_internal_mempool_reset(
    nxt_mempool_t *pool)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (pool == NULL)
    {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    if (!nxt_object_is_registered(&pool->obj_header)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BAD_OBJECT;
    }
    if (pool->stats.used_blocks != 0U) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BUSY;
    }
    nxt_mempool_node_t *node = pool->memory;
    pool->free_list = node;
    for (uint32_t i = 1U; i < pool->config.block_count; ++i) {
        node->next = (nxt_mempool_node_t *)((uint8_t *)node + pool->config.block_size);
        node = node->next;
    }
    node->next = NULL;
    memset(&pool->stats, 0, sizeof(pool->stats));
    pool->stats.free_blocks = pool->config.block_count;
    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/*==============================================================================
 * Statistics
 *============================================================================*/

/* Copy a consistent statistics snapshot. */
nxt_kernel_status_t
__nxt_internal_mempool_get_stats(
    const nxt_mempool_t *pool,
    nxt_mempool_stats_t *stats)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if ((pool == NULL) ||
        (stats == NULL))
    {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    *stats = pool->stats;

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/*==============================================================================
 * Getters
 *============================================================================*/

/* Return configured aligned block size without validating the pool pointer. */
uint32_t
__nxt_internal_mempool_get_block_size(
    const nxt_mempool_t *pool)
{
    if (pool == NULL) {
        return 0U;
    }
    return pool->config.block_size;
}

/* Return configured block count without validating the pool pointer. */
uint32_t
__nxt_internal_mempool_get_block_count(
    const nxt_mempool_t *pool)
{
    if (pool == NULL) {
        return 0U;
    }
    return pool->config.block_count;
}

/* Return the free-block counter without validating the pool pointer. */
uint32_t
__nxt_internal_mempool_get_free_blocks(
    const nxt_mempool_t *pool)
{
    if (pool == NULL) {
        return 0U;
    }
    return pool->stats.free_blocks;
}

/* Return the used-block counter without validating the pool pointer. */
uint32_t
__nxt_internal_mempool_get_used_blocks(
    const nxt_mempool_t *pool)
{
    if (pool == NULL) {
        return 0U;
    }
    return pool->stats.used_blocks;
}

/* Derive empty state solely from the used-block statistic. */
bool
__nxt_internal_mempool_is_empty(
    const nxt_mempool_t *pool)
{
    if (pool == NULL) {
        return 0U;
    }
    return (pool->stats.used_blocks == 0U);
}

/* Derive full state solely from the free-block statistic. */
bool
__nxt_internal_mempool_is_full(
    const nxt_mempool_t *pool)
{
    if (pool == NULL) {
        return 0U;
    }
    return (pool->stats.free_blocks == 0U);
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
