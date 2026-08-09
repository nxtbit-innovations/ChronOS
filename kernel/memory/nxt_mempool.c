/******************************************************************************
 * @file    nxt_mempool.c
 * @author  NxtCore-SRT
 * @brief   Fixed-size memory pool implementation.
 ******************************************************************************/

#include "nxt_mempool.h"

#include <string.h>

/*==============================================================================
 * Internal Free Block
 *============================================================================*/

/*
 * When a block is free, its first word stores the pointer
 * to the next free block.
 */
typedef struct nxt_mempool_node
{
    struct nxt_mempool_node *next;

} nxt_mempool_node_t;

/*==============================================================================
 * Internal Helpers
 *============================================================================*/

static uint32_t
nxt_mempool_align_size(
    uint32_t size)
{
    return (size + (NXT_MEMPOOL_ALIGNMENT - 1U)) &
           ~(NXT_MEMPOOL_ALIGNMENT - 1U);
}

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

nxt_kernel_status_t
nxt_mempool_create(
    nxt_mempool_t *pool,
    void *memory,
    uint32_t block_count,
    uint32_t block_size)
{
    uint32_t i;
    nxt_kernel_status_t status;

    nxt_mempool_node_t *node;

    if ((pool == NULL) ||
        (memory == NULL) ||
        (block_count == 0U) ||
        (block_size == 0U))
    {
        return NXT_KERNEL_NULL_PTR;
    }

    memset(pool, 0, sizeof(nxt_mempool_t));

    block_size = nxt_mempool_align_size(block_size);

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
        return status;
    }

    return NXT_KERNEL_OK;
}

/*==============================================================================
 * Destroy
 *============================================================================*/

nxt_kernel_status_t
nxt_mempool_destroy(
    nxt_mempool_t *pool)
{
    if (pool == NULL)
    {
        return NXT_KERNEL_NULL_PTR;
    }

    return nxt_object_destroy(&pool->obj_header);
}

/*==============================================================================
 * Allocate
 *============================================================================*/

nxt_kernel_status_t
nxt_mempool_alloc(
    nxt_mempool_t *pool,
    void **block,
    uint32_t timeout)
{
    nxt_mempool_node_t *node;

    (void)timeout;

    if ((pool == NULL) ||
        (block == NULL)) {
        return NXT_KERNEL_NULL_PTR;
    }

    if (pool->free_list == NULL) {
        pool->stats.allocation_failures++;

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

    return NXT_KERNEL_OK;
}

/*==============================================================================
 * Free
 *============================================================================*/

nxt_kernel_status_t
nxt_mempool_free(
    nxt_mempool_t *pool,
    void *block)
{
    nxt_mempool_node_t *node;

    if ((pool == NULL) ||
        (block == NULL))
    {
        return NXT_KERNEL_NULL_PTR;
    }

    if (!nxt_mempool_block_valid(pool, block))
    {
        return NXT_KERNEL_INVALID_PARAM;
    }

    node = (nxt_mempool_node_t *)block;

    node->next =
        (nxt_mempool_node_t *)pool->free_list;

    pool->free_list = node;

    pool->stats.free_blocks++;

    pool->stats.used_blocks--;

    pool->stats.free_count++;

    return NXT_KERNEL_OK;
}

/*==============================================================================
 * Reset
 *============================================================================*/

nxt_kernel_status_t
nxt_mempool_reset(
    nxt_mempool_t *pool)
{
    if (pool == NULL)
    {
        return NXT_KERNEL_NULL_PTR;
    }

    return nxt_mempool_create(
        pool,
        pool->memory,
        pool->config.block_count,
        pool->config.block_size);
}

/*==============================================================================
 * Statistics
 *============================================================================*/

nxt_kernel_status_t
nxt_mempool_get_stats(
    const nxt_mempool_t *pool,
    nxt_mempool_stats_t *stats)
{
    if ((pool == NULL) ||
        (stats == NULL))
    {
        return NXT_KERNEL_NULL_PTR;
    }

    *stats = pool->stats;

    return NXT_KERNEL_OK;
}

/*==============================================================================
 * Getters
 *============================================================================*/

uint32_t
nxt_mempool_get_block_size(
    const nxt_mempool_t *pool)
{
    return pool->config.block_size;
}

uint32_t
nxt_mempool_get_block_count(
    const nxt_mempool_t *pool)
{
    return pool->config.block_count;
}

uint32_t
nxt_mempool_get_free_blocks(
    const nxt_mempool_t *pool)
{
    return pool->stats.free_blocks;
}

uint32_t
nxt_mempool_get_used_blocks(
    const nxt_mempool_t *pool)
{
    return pool->stats.used_blocks;
}

bool
nxt_mempool_is_empty(
    const nxt_mempool_t *pool)
{
    return (pool->stats.used_blocks == 0U);
}

bool
nxt_mempool_is_full(
    const nxt_mempool_t *pool)
{
    return (pool->stats.free_blocks == 0U);
}