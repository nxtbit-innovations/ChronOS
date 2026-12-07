/******************************************************************************
 * @file    nxt_mempool.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Fixed-size memory-pool allocator interface.
 *
 * @details
 * Public task services are declared in nxt_api.h; include that header to call
 * this component through the validated user API.
 *
 * Partitions caller-owned storage into equal, aligned blocks and links free
 * blocks through a pointer stored in the first word of each block. Allocation
 * removes the free-list head and free pushes a block back onto the head, giving
 * constant-time allocation without dynamic allocation or external metadata;
 * free scans the free list to reject duplicate releases.
 *
 * @note
 * The current allocator does not block: allocation requires NXT_NO_WAIT and
 * the embedded waiter list is reserved for future use.
 *
 * @warning
 * Public operations validate access through SVC; backends serialize free-list
 * updates. Free checks duplicates with a bounded-by-capacity scan. The caller
 * owns the backing region throughout the pool lifetime.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_MEMPOOL_H
#define NXT_MEMPOOL_H

#ifdef __cplusplus
extern "C" {
#endif

/*==============================================================================
 * Includes
 *============================================================================*/

#include <stdint.h>
#include <stdbool.h>

#include "nxt_kernel_status.h"
#include "nxt_object.h"
#include "nxt_list.h"

/*==============================================================================
 * Configuration
 *============================================================================*/

#ifndef NXT_MEMPOOL_ALIGNMENT
/**
 * @brief Block-size alignment used when constructing a pool.
 * @warning Must be a nonzero power of two and at least large enough to store
 *          the target's free-list pointer.
 */
#define NXT_MEMPOOL_ALIGNMENT        (4U)
#endif

/*==============================================================================
 * Memory Pool Configuration
 *============================================================================*/

/**
 * @brief Memory pool configuration.
 *
 * These values are fixed after pool creation.
 */
typedef struct
{
    uint32_t block_size; /**< Aligned bytes reserved for each block. */

    uint32_t block_count; /**< Total number of blocks in the backing region. */

} nxt_mempool_config_t;

/*==============================================================================
 * Memory Pool Statistics
 *============================================================================*/

/**
 * @brief Runtime statistics.
 */
typedef struct
{
    uint32_t free_blocks; /**< Blocks currently reported as free. */

    uint32_t used_blocks; /**< Blocks currently reported as allocated. */

    uint32_t peak_used_blocks; /**< Maximum simultaneous used-block count. */

    uint32_t allocation_count; /**< Successful allocations since creation/reset. */

    uint32_t free_count; /**< Successful frees since creation/reset. */

    uint32_t allocation_failures; /**< Allocations attempted with no free block. */

} nxt_mempool_stats_t;

/*==============================================================================
 * Memory Pool Object
 *============================================================================*/

/**
 * @brief Memory pool object.
 */
typedef struct
{
    nxt_object_header_t obj_header; /**< Kernel validation and registry metadata. */
    void *memory; /**< Caller-owned start of the backing region. */
    void *free_list; /**< Head block in the intrusive free list, or NULL. */
    nxt_mempool_config_t config; /**< Immutable geometry after creation. */
    nxt_mempool_stats_t stats; /**< Unsynchronized operation counters. */
    nxt_list_t wait_list; /**< Reserved allocation-waiter list; currently unused. */

} nxt_mempool_t;

/*==============================================================================
 *                       PRIVATE COMPONENT IMPLEMENTATION
 *============================================================================*/

/**
 * @note These privileged backends are for validated kernel callers. Public
 *       task code includes nxt_api.h for service declarations and wrappers.
 */

/** @brief Initialize and register a fixed-size memory pool. */
nxt_kernel_status_t __nxt_internal_mempool_create(
    nxt_mempool_t *pool,
    void *memory,
    uint32_t block_count,
    uint32_t block_size
);

/** @brief Destroy a memory pool. */
nxt_kernel_status_t __nxt_internal_mempool_destroy(
    nxt_mempool_t *pool
);

/** @brief Allocate one block. */
nxt_kernel_status_t __nxt_internal_mempool_alloc(
    nxt_mempool_t *pool,
    void **block,
    uint32_t timeout
);

/** @brief Return a block to the pool. */
nxt_kernel_status_t __nxt_internal_mempool_free(
    nxt_mempool_t *pool,
    void *block
);

/** @brief Reset a memory pool. */
nxt_kernel_status_t __nxt_internal_mempool_reset(
    nxt_mempool_t *pool
);

/** @brief Get runtime statistics. */
nxt_kernel_status_t __nxt_internal_mempool_get_stats(
    const nxt_mempool_t *pool,
    nxt_mempool_stats_t *stats
);

/** @brief Get block size. */
uint32_t __nxt_internal_mempool_get_block_size(
    const nxt_mempool_t *pool
);

/** @brief Get block count. */
uint32_t __nxt_internal_mempool_get_block_count(
    const nxt_mempool_t *pool
);

/** @brief Get number of free blocks. */
uint32_t __nxt_internal_mempool_get_free_blocks(
    const nxt_mempool_t *pool
);

/** @brief Get number of used blocks. */
uint32_t __nxt_internal_mempool_get_used_blocks(
    const nxt_mempool_t *pool
);

/** @brief Check whether pool is empty. */
bool __nxt_internal_mempool_is_empty(
    const nxt_mempool_t *pool
);

/** @brief Check whether pool is full. */
bool __nxt_internal_mempool_is_full(
    const nxt_mempool_t *pool
);


#ifdef __cplusplus
}
#endif

#endif /* NXT_MEMPOOL_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
