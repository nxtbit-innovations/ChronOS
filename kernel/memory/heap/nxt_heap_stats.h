/******************************************************************************
 * @file    nxt_heap_stats.h
 * @author  NxtCore-SRT
 * @brief   Kernel heap statistics definitions.
 *
 * This header provides:
 *   - Heap usage statistics
 *   - Allocation statistics
 *   - Free memory statistics
 *   - Fragmentation information
 *
 * Configuration:
 *   - NXT_CONFIG_HEAP
 *
 * Dependencies:
 *   - nxt_config.h
 *
 * Copyright:
 *   Copyright (c) 2026 NxtCore-SRT
 *
 * License:
 *   <Project license>
 ******************************************************************************/

#ifndef NXT_HEAP_STATS_H
#define NXT_HEAP_STATS_H

#ifdef __cplusplus
extern "C" {
#endif


/* ============================================================================
 * Includes
 * ========================================================================== */

#include <stddef.h>
#include <stdint.h>

#include "nxt_config.h"


/* ============================================================================
 * Configuration / Build Switches
 * ========================================================================== */

#ifndef CONFIG_NXT_HEAP_ENABLE
#define CONFIG_NXT_HEAP_ENABLE    1
#endif

#if CONFIG_NXT_HEAP_STATS

/* ============================================================================
 * Public Macros
 * ========================================================================== */


/* ============================================================================
 * Public Constants
 * ========================================================================== */


/* ============================================================================
 * Public Types
 * ========================================================================== */

/**
 * @brief Runtime heap statistics.
 */
typedef struct
{
    /**
     * @brief Total usable heap size in bytes.
     */
    size_t total_size;

    /**
     * @brief Currently free memory in bytes.
     */
    size_t free_size;

    /**
     * @brief Currently allocated memory in bytes.
     */
    size_t used_size;

    /**
     * @brief Largest currently available contiguous block.
     */
    size_t largest_free_block;

    /**
     * @brief Number of successful allocations.
     */
    uint32_t allocation_count;

    /**
     * @brief Number of successful frees.
     */
    uint32_t free_count;

    /**
     * @brief Peak allocated memory.
     */
    size_t peak_used;

    /**
     * @brief Number of currently allocated blocks.
     */
    uint32_t active_blocks;

    /**
     * @brief Number of currently free blocks.
     */
    uint32_t free_blocks;

} nxt_heap_stats_t;


/* ============================================================================
 * Public Structures
 * ========================================================================== */


/* ============================================================================
 * Public API
 * ========================================================================== */


/* ============================================================================
 * Inline API
 * ========================================================================== */


#endif

/* ============================================================================
 * C++ Compatibility
 * ========================================================================== */

#ifdef __cplusplus
}
#endif

#endif /* NXT_HEAP_STATS_H */
