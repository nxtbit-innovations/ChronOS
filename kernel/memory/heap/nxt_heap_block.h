/******************************************************************************
 * @file    nxt_heap_block.h
 * @author  NxtCore-SRT
 * @brief   Internal heap block definitions.
 *
 * @details
 *
 * This header defines the metadata used internally by the NxtCore heap
 * allocator. It should not be included by application code.
 *
 * Responsibilities:
 *
 *   - Define heap block metadata
 *   - Define block allocation state
 *   - Define block alignment requirements
 *   - Provide block size calculations
 *
 * Design notes:
 *
 *   - Blocks are maintained in address order.
 *   - Free blocks contain the free-list link in their payload area.
 *   - Allocated blocks do not require a free-list link.
 *   - Block addresses are aligned to NXT_HEAP_ALIGNMENT.
 *
 ******************************************************************************/

#ifndef NXT_HEAP_BLOCK_H
#define NXT_HEAP_BLOCK_H

#ifdef __cplusplus
extern "C" {
#endif


/* ============================================================================
 * Includes
 * ========================================================================== */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "nxt_heap.h"


/* ============================================================================
 * Private Definitions
 * ========================================================================== */

/**
 * @brief Allocation-state marker.
 */
#define NXT_HEAP_BLOCK_FREE       0x46524545UL

/**
 * @brief Allocated-state marker.
 */
#define NXT_HEAP_BLOCK_ALLOCATED  0x414C4C4FUL


/**
 * @brief Block alignment mask.
 */
#define NXT_HEAP_ALIGNMENT_MASK \
    (NXT_HEAP_ALIGNMENT - 1U)


/* ============================================================================
 * Private Types
 * ========================================================================== */

/**
 * @brief Heap block header.
 *
 * The header exists immediately before the user payload.
 */
typedef struct nxt_heap_block
{
    /**
     * @brief Total block size including this header.
     */
    size_t size;

    /**
     * @brief Allocation state marker.
     */
    uint32_t state;

    /**
     * @brief Previous physical block.
     */
    struct nxt_heap_block *prev;

    /**
     * @brief Next physical block.
     */
    struct nxt_heap_block *next;

} nxt_heap_block_t;


/* ============================================================================
 * Private Variables
 * ========================================================================== */


/* ============================================================================
 * Private Function Declarations
 * ========================================================================== */


/* ============================================================================
 * Public Functions
 * ========================================================================== */


/* ============================================================================
 * Private Functions
 * ========================================================================== */


/* ============================================================================
 * C++ Compatibility
 * ========================================================================== */

#ifdef __cplusplus
}
#endif

#endif /* NXT_HEAP_BLOCK_H */
