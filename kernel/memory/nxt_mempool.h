/******************************************************************************
 * @file    nxt_mempool.h
 * @author  NxtCore-SRT
 * @brief   Fixed-size memory pool allocator.
 *
 * Features:
 *  - Static memory pools
 *  - Deterministic O(1) allocation/free
 *  - Fixed-size blocks
 *  - No memory fragmentation
 *  - Runtime statistics
 *  - Thread-safe
 *  - Timeout support
 *
 * Future:
 *  - ISR allocation/free
 *  - Dynamic object allocation
 *  - Allocation tracing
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

#include "nxt_kernel.h"
#include "nxt_object.h"
#include "nxt_list.h"

/*==============================================================================
 * Configuration
 *============================================================================*/

#ifndef NXT_MEMPOOL_ALIGNMENT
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
    uint32_t block_size;

    uint32_t block_count;

} nxt_mempool_config_t;

/*==============================================================================
 * Memory Pool Statistics
 *============================================================================*/

/**
 * @brief Runtime statistics.
 */
typedef struct
{
    uint32_t free_blocks;

    uint32_t used_blocks;

    uint32_t peak_used_blocks;

    uint32_t allocation_count;

    uint32_t free_count;

    uint32_t allocation_failures;

} nxt_mempool_stats_t;

/*==============================================================================
 * Memory Pool Object
 *============================================================================*/

/**
 * @brief Memory pool object.
 */
typedef struct
{
    /* Common kernel object header */
    nxt_object_header_t obj_header;

    /* User supplied memory region */
    void *memory;

    /* First free block */
    void *free_list;

    /* Pool configuration */
    nxt_mempool_config_t config;

    /* Runtime statistics */
    nxt_mempool_stats_t stats;

    /* Waiting tasks */
    nxt_list_t wait_list;

} nxt_mempool_t;

/*==============================================================================
 * API
 *============================================================================*/

/**
 * @brief Create a memory pool.
 *
 * @param pool         Memory pool object.
 * @param memory       User supplied memory region.
 * @param block_count  Number of blocks.
 * @param block_size   Size of each block.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t
nxt_mempool_create(
    nxt_mempool_t *pool,
    void *memory,
    uint32_t block_count,
    uint32_t block_size);

/**
 * @brief Destroy a memory pool.
 *
 * @param pool Memory pool.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t
nxt_mempool_destroy(
    nxt_mempool_t *pool);

/**
 * @brief Allocate one block.
 *
 * @param pool      Memory pool.
 * @param block     Returned block.
 * @param timeout   Timeout in ticks.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t
nxt_mempool_alloc(
    nxt_mempool_t *pool,
    void **block,
    uint32_t timeout);

/**
 * @brief Return a block to the pool.
 *
 * @param pool   Memory pool.
 * @param block  Block pointer.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t
nxt_mempool_free(
    nxt_mempool_t *pool,
    void *block);

/**
 * @brief Reset a memory pool.
 *
 * All blocks become free.
 *
 * @param pool Memory pool.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t
nxt_mempool_reset(
    nxt_mempool_t *pool);

/**
 * @brief Get runtime statistics.
 *
 * @param pool   Memory pool.
 * @param stats  Output statistics.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t
nxt_mempool_get_stats(
    const nxt_mempool_t *pool,
    nxt_mempool_stats_t *stats);

/**
 * @brief Get block size.
 *
 * @param pool Memory pool.
 *
 * @return Block size in bytes.
 */
uint32_t
nxt_mempool_get_block_size(
    const nxt_mempool_t *pool);

/**
 * @brief Get block count.
 *
 * @param pool Memory pool.
 *
 * @return Total number of blocks.
 */
uint32_t
nxt_mempool_get_block_count(
    const nxt_mempool_t *pool);

/**
 * @brief Get number of free blocks.
 *
 * @param pool Memory pool.
 *
 * @return Number of free blocks.
 */
uint32_t
nxt_mempool_get_free_blocks(
    const nxt_mempool_t *pool);

/**
 * @brief Get number of used blocks.
 *
 * @param pool Memory pool.
 *
 * @return Number of allocated blocks.
 */
uint32_t
nxt_mempool_get_used_blocks(
    const nxt_mempool_t *pool);

/**
 * @brief Check whether pool is empty.
 *
 * @param pool Memory pool.
 *
 * @return true if no allocated blocks exist.
 */
bool
nxt_mempool_is_empty(
    const nxt_mempool_t *pool);

/**
 * @brief Check whether pool is full.
 *
 * @param pool Memory pool.
 *
 * @return true if no free blocks remain.
 */
bool
nxt_mempool_is_full(
    const nxt_mempool_t *pool);

#ifdef __cplusplus
}
#endif

#endif /* NXT_MEMPOOL_H */
