/******************************************************************************
 * @file    nxt_mempool.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Fixed-size memory-pool allocator interface.
 *
 * @details
 * Partitions caller-owned storage into equal, aligned blocks and links free
 * blocks through a pointer stored in the first word of each block. Allocation
 * removes the free-list head and free pushes a block back onto the head, giving
 * constant-time operations without dynamic allocation or external metadata.
 *
 * @note
 * The current allocator does not block: allocation ignores its timeout and
 * the embedded waiter list is reserved for future use.
 *
 * @warning
 * Operations are not synchronized. External serialization is required across
 * tasks and interrupt contexts. The caller owns the backing region and must
 * keep it valid for the pool lifetime and all outstanding blocks.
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

#include "nxt_kernel.h"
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
 * API
 *============================================================================*/

/**
 * @brief Create a memory pool.
 *
 * @param[out] pool Pool object to initialize and register.
 * @param[in,out] memory Caller-owned backing region overwritten with free-list
 *                       links while blocks are free.
 * @param[in] block_count Nonzero number of blocks.
 * @param[in] block_size Nonzero requested bytes per block; rounded upward to
 *                       NXT_MEMPOOL_ALIGNMENT.
 *
 * @retval NXT_KERNEL_OK Pool initialized and registered.
 * @retval NXT_KERNEL_NULL_PTR Any pointer is NULL, or either numeric argument
 *                             is zero in the current implementation.
 * @return An error from nxt_object_register().
 *
 * @warning The API receives no region length. @p memory must be suitably
 *          aligned and provide at least aligned block_size times block_count
 *          bytes. Arithmetic overflow is not checked.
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
 * @param[in,out] pool Pool object to destroy.
 *
 * @retval NXT_KERNEL_NULL_PTR @p pool is NULL.
 * @return Status returned by nxt_object_destroy().
 * @warning Outstanding blocks are not checked or reclaimed, and pool-specific
 *          pointers/statistics are not cleared.
 */
nxt_kernel_status_t
nxt_mempool_destroy(
    nxt_mempool_t *pool);

/**
 * @brief Allocate one block.
 *
 * @param[in,out] pool Pool from which to allocate.
 * @param[out] block Destination for the allocated block pointer.
 * @param[in] timeout Ignored by the current implementation.
 *
 * @retval NXT_KERNEL_OK One block removed from the free-list head.
 * @retval NXT_KERNEL_NULL_PTR @p pool or @p block is NULL.
 * @retval NXT_KERNEL_MEM_FAIL No free block exists; failure count incremented.
 * @warning The object header is not validated, so a destroyed or uninitialized
 *          pool may be accessed.
 */
nxt_kernel_status_t
nxt_mempool_alloc(
    nxt_mempool_t *pool,
    void **block,
    uint32_t timeout);

/**
 * @brief Return a block to the pool.
 *
 * @param[in,out] pool Pool to receive the block.
 * @param[in,out] block Exact block-start address returned by this pool.
 *
 * @retval NXT_KERNEL_OK Block pushed onto the free-list head.
 * @retval NXT_KERNEL_NULL_PTR @p pool or @p block is NULL.
 * @retval NXT_KERNEL_INVALID_PARAM Address is outside the pool or not aligned
 *                                  to a block boundary.
 * @warning Allocation state is not tracked. Double free is accepted and can
 *          create a free-list cycle and underflow/overflow statistics.
 */
nxt_kernel_status_t
nxt_mempool_free(
    nxt_mempool_t *pool,
    void *block);

/**
 * @brief Reset a memory pool.
 *
 * Reconstructs the free list and clears statistics by calling create again.
 *
 * @param[in,out] pool Pool to reset.
 *
 * @retval NXT_KERNEL_NULL_PTR @p pool is NULL.
 * @return Status returned by nxt_mempool_create().
 * @warning Outstanding blocks become logically free. The current implementation
 *          also clears an object that is still registered and registers it
 *          again, which can corrupt or duplicate registry linkage.
 */
nxt_kernel_status_t
nxt_mempool_reset(
    nxt_mempool_t *pool);

/**
 * @brief Get runtime statistics.
 *
 * @param[in] pool Pool to query.
 * @param[out] stats Destination for a statistics snapshot.
 *
 * @retval NXT_KERNEL_OK Statistics copied.
 * @retval NXT_KERNEL_NULL_PTR Either pointer is NULL.
 * @warning No object validation or synchronization is performed.
 */
nxt_kernel_status_t
nxt_mempool_get_stats(
    const nxt_mempool_t *pool,
    nxt_mempool_stats_t *stats);

/**
 * @brief Get block size.
 *
 * @param[in] pool Pool to query.
 *
 * @return Aligned block size in bytes.
 * @warning @p pool must be non-NULL and initialized; it is not validated.
 */
uint32_t
nxt_mempool_get_block_size(
    const nxt_mempool_t *pool);

/**
 * @brief Get block count.
 *
 * @param[in] pool Pool to query.
 *
 * @return Configured total number of blocks.
 * @warning @p pool must be non-NULL and initialized; it is not validated.
 */
uint32_t
nxt_mempool_get_block_count(
    const nxt_mempool_t *pool);

/**
 * @brief Get number of free blocks.
 *
 * @param[in] pool Pool to query.
 *
 * @return Current free-block statistic.
 * @warning @p pool must be non-NULL and initialized; it is not validated.
 */
uint32_t
nxt_mempool_get_free_blocks(
    const nxt_mempool_t *pool);

/**
 * @brief Get number of used blocks.
 *
 * @param[in] pool Pool to query.
 *
 * @return Current used-block statistic.
 * @warning @p pool must be non-NULL and initialized; it is not validated.
 */
uint32_t
nxt_mempool_get_used_blocks(
    const nxt_mempool_t *pool);

/**
 * @brief Check whether pool is empty.
 *
 * @param[in] pool Pool to query.
 *
 * @retval true used_blocks is zero.
 * @retval false used_blocks is nonzero.
 * @warning @p pool must be non-NULL and initialized; it is not validated.
 */
bool
nxt_mempool_is_empty(
    const nxt_mempool_t *pool);

/**
 * @brief Check whether pool is full.
 *
 * @param[in] pool Pool to query.
 *
 * @retval true free_blocks is zero.
 * @retval false free_blocks is nonzero.
 * @warning @p pool must be non-NULL and initialized; it is not validated.
 */
bool
nxt_mempool_is_full(
    const nxt_mempool_t *pool);

#ifdef __cplusplus
}
#endif

#endif /* NXT_MEMPOOL_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
