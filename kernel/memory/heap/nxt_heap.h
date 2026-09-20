/******************************************************************************
 * @file    nxt_heap.h
 * @author  NxtCore-SRT
 * @brief   Kernel dynamic heap memory management.
 *
 * This header provides:
 *   - Initialization of a fixed-size heap region
 *   - Variable-size dynamic memory allocation
 *   - Zero-initialized allocation
 *   - Memory release
 *   - Heap usage statistics
 *
 * Configuration:
 *   - NXT_CONFIG_HEAP
 *   - NXT_CONFIG_HEAP_ALIGNMENT
 *   - NXT_CONFIG_HEAP_MAX_SIZE
 *
 * Dependencies:
 *   - nxt_config.h
 *   - nxt_heap_stats.h
 *
 * Copyright:
 *   Copyright (c) 2026 NxtCore-SRT
 *
 * License:
 *   <Project license>
 ******************************************************************************/

#ifndef NXT_HEAP_H
#define NXT_HEAP_H

#ifdef __cplusplus
extern "C" {
#endif


/* ============================================================================
 * Includes
 * ========================================================================== */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "nxt_config.h"
#include "nxt_heap_stats.h"


/* ============================================================================
 * Configuration / Build Switches
 * ========================================================================== */

/**
 * @brief Enable/disable the kernel heap.
 *
 * This value is normally supplied by nxt_config.h.
 */
#ifndef CONFIG_NXT_HEAP_ENABLE
#define CONFIG_NXT_HEAP_ENABLE    1
#endif


/**
 * @brief Heap alignment requirement.
 *
 * Cortex-M systems should normally use 8-byte alignment.
 */
#ifndef CONFIG_NXT_HEAP_ALIGNMENT
#define CONFIG_NXT_HEAP_ALIGNMENT    8U
#endif


/**
 * @brief Maximum supported heap size.
 *
 * This limit is used for validation and statistics.
 */
#ifndef CONFIG_NXT_HEAP_MAX_SIZE
#define CONFIG_NXT_HEAP_MAX_SIZE    (1024U * 64U)
#endif


/* ============================================================================
 * Public Macros
 * ========================================================================== */

/**
 * @brief Required alignment for heap allocations.
 */
#define NXT_HEAP_ALIGNMENT    CONFIG_NXT_HEAP_ALIGNMENT


/**
 * @brief Minimum useful payload size.
 *
 * Small allocations are rounded up to this size so that a freed
 * block can still contain the internal free-list metadata.
 */
#define NXT_HEAP_MIN_ALLOC_SIZE    8U


/* ============================================================================
 * Public Constants
 * ========================================================================== */

/**
 * @brief Invalid heap size.
 */
#define NXT_HEAP_INVALID_SIZE    0U


/* ============================================================================
 * Public Types
 * ========================================================================== */

/**
 * @brief Heap operation/status.
 */
typedef enum
{
    /**
     * @brief Operation completed successfully.
     */
    NXT_HEAP_STATUS_OK = 0,

    /**
     * @brief Invalid argument.
     */
    NXT_HEAP_STATUS_INVALID,

    /**
     * @brief Heap has already been initialized.
     */
    NXT_HEAP_STATUS_ALREADY_INITIALIZED,

    /**
     * @brief Heap has not been initialized.
     */
    NXT_HEAP_STATUS_NOT_INITIALIZED,

    /**
     * @brief Requested allocation could not be satisfied.
     */
    NXT_HEAP_STATUS_OUT_OF_MEMORY,

    /**
     * @brief Heap memory or block metadata is invalid.
     */
    NXT_HEAP_STATUS_CORRUPTED,

    /**
     * @brief Operation was requested from an unsupported context.
     */
    NXT_HEAP_STATUS_INVALID_CONTEXT,

} nxt_heap_status_t;


/**
 * @brief Heap configuration.
 *
 * Contains the memory region used by the heap.
 */
typedef struct
{
    /**
     * @brief Start address of the heap memory region.
     */
    void *memory;

    /**
     * @brief Size of the heap memory region in bytes.
     */
    size_t size;

} nxt_heap_config_t;


/**
 * @brief Heap runtime object.
 *
 * Represents the runtime state of the kernel heap.
 */
typedef struct
{
    /**
     * @brief Heap start address.
     */
    uintptr_t start;

    /**
     * @brief Heap end address.
     */
    uintptr_t end;

    /**
     * @brief Total usable heap size.
     */
    size_t total_size;

    /**
     * @brief Whether the heap has been initialized.
     */
    bool initialized;

} nxt_heap_t;


/* ============================================================================
 * Public API
 * ========================================================================== */

/**
 * @brief Initialize the kernel heap.
 *
 * Initializes the supplied memory region as one contiguous free block.
 *
 * @return
 *     NXT_HEAP_STATUS_OK on success.
 *
 * @return
 *     NXT_HEAP_STATUS_INVALID if the configuration is invalid.
 *
 * @return
 *     NXT_HEAP_STATUS_ALREADY_INITIALIZED if the heap is already initialized.
 */
nxt_heap_status_t
nxt_heap_init(
    void
);


/**
 * @brief Allocate dynamic memory from the kernel heap.
 *
 * The requested size is rounded up to the configured alignment.
 *
 * @param[in] size
 *     Number of bytes requested.
 *
 * @return
 *     Pointer to an aligned memory region on success.
 *
 * @return
 *     NULL if the allocation cannot be satisfied.
 */
void *
nxt_heap_malloc(
    size_t size
);


/**
 * @brief Allocate zero-initialized dynamic memory.
 *
 * Allocates memory for count elements of size bytes and initializes
 * the allocated memory to zero.
 *
 * @param[in] count
 *     Number of elements.
 *
 * @param[in] size
 *     Size of each element in bytes.
 *
 * @return
 *     Pointer to zero-initialized memory on success.
 *
 * @return
 *     NULL if the allocation cannot be satisfied.
 */
void *
nxt_heap_calloc(
    size_t count,
    size_t size
);


/**
 * @brief Release dynamically allocated memory.
 *
 * The supplied pointer must have been returned by nxt_heap_alloc()
 * or nxt_heap_calloc() and must not already have been released.
 *
 * @param[in] ptr
 *     Pointer to previously allocated memory.
 */
void
nxt_heap_free(
    void *ptr
);

#if CONFIG_NXT_HEAP_STATS
/**
 * @brief Get current heap statistics.
 *
 * @param[out] stats
 *     Pointer to the structure receiving heap statistics.
 *
 * @return
 *     NXT_HEAP_STATUS_OK on success.
 *
 * @return
 *     NXT_HEAP_STATUS_INVALID if stats is NULL.
 *
 * @return
 *     NXT_HEAP_STATUS_NOT_INITIALIZED if the heap is not initialized.
 */
nxt_heap_status_t
nxt_heap_get_stats(
    nxt_heap_stats_t *stats
);
#endif

/**
 * @brief Check whether the heap is initialized.
 *
 * @return
 *     true if the heap is initialized.
 *
 * @return
 *     false otherwise.
 */
bool
nxt_heap_is_initialized(void);


/* ============================================================================
 * C++ Compatibility
 * ========================================================================== */

#ifdef __cplusplus
}
#endif

#endif /* NXT_HEAP_H */
