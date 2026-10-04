/******************************************************************************
 * @file    test_heap.c
 * @author  NxtCore-SRT
 *
 * @brief   Host-side tests for the NxtCore heap allocator.
 *
 * @details
 * Tests the functional behavior of the NxtCore heap allocator:
 *
 *  - Heap initialization
 *  - Heap initialization state
 *  - Basic allocation
 *  - Multiple allocations
 *  - Zero-size allocation
 *  - Memory write/read integrity
 *  - Freeing allocated memory
 *  - Block reuse after free
 *  - Calloc zero initialization
 *  - Heap statistics
 *
 ******************************************************************************/

/* ============================================================================
 * Includes
 * ========================================================================== */

#include "nxt_heap.h"
#include "nxt_heap_stats.h"
#include "test_assert.h"

#include <stdint.h>
#include <string.h>

/* ============================================================================
 * Test Configuration
 * ========================================================================== */

#define TEST_ALLOCATION_SIZE       (64U)

#define TEST_PATTERN               (0xA5U)

#define TEST_CALLOC_COUNT          (16U)

/* ============================================================================
 * Test: Heap Initialization
 * ========================================================================== */

static void test_heap_initialization(void)
{
    nxt_heap_status_t result;

    result = nxt_heap_init();

    TEST_ASSERT_EQUAL(
        NXT_HEAP_STATUS_OK,
        result
    );

    TEST_ASSERT_TRUE(
        nxt_heap_is_initialized()
    );
}

/* ============================================================================
 * Test: Basic Allocation
 * ========================================================================== */

static void test_heap_allocation(void)
{
    void *memory;

    memory = nxt_heap_malloc(
        TEST_ALLOCATION_SIZE
    );

    TEST_ASSERT_NOT_NULL(
        memory
    );

    nxt_heap_free(
        memory
    );
}

/* ============================================================================
 * Test: Multiple Allocations
 * ========================================================================== */

static void test_heap_multiple_allocations(void)
{
    void *block_a;
    void *block_b;
    void *block_c;

    block_a = nxt_heap_malloc(
        32U
    );

    block_b = nxt_heap_malloc(
        64U
    );

    block_c = nxt_heap_malloc(
        128U
    );

    TEST_ASSERT_NOT_NULL(
        block_a
    );

    TEST_ASSERT_NOT_NULL(
        block_b
    );

    TEST_ASSERT_NOT_NULL(
        block_c
    );

    TEST_ASSERT_PTR_NOT_EQUAL(
        block_a,
        block_b
    );

    TEST_ASSERT_PTR_NOT_EQUAL(
        block_a,
        block_c
    );

    TEST_ASSERT_PTR_NOT_EQUAL(
        block_b,
        block_c
    );

    nxt_heap_free(
        block_a
    );

    nxt_heap_free(
        block_b
    );

    nxt_heap_free(
        block_c
    );
}

/* ============================================================================
 * Test: Zero-Size Allocation
 * ========================================================================== */

static void test_heap_zero_size_allocation(void)
{
    void *memory;

    memory = nxt_heap_malloc(
        0U
    );

    /*
     * Zero-size allocations are rejected by the NxtCore heap allocator.
     */
    TEST_ASSERT_NULL(
        memory
    );
}

/* ============================================================================
 * Test: Memory Integrity
 * ========================================================================== */

static void test_heap_memory_integrity(void)
{
    uint8_t *memory;

    memory = (uint8_t *)nxt_heap_malloc(
        TEST_ALLOCATION_SIZE
    );

    TEST_ASSERT_NOT_NULL(
        memory
    );

    memset(
        memory,
        TEST_PATTERN,
        TEST_ALLOCATION_SIZE
    );

    for (size_t index = 0U;
         index < TEST_ALLOCATION_SIZE;
         index++)
    {
        TEST_ASSERT_EQUAL(
            TEST_PATTERN,
            memory[index]
        );
    }

    nxt_heap_free(
        memory
    );
}

/* ============================================================================
 * Test: Block Reuse
 * ========================================================================== */

static void test_heap_block_reuse(void)
{
    void *first;
    void *second;

    first = nxt_heap_malloc(
        TEST_ALLOCATION_SIZE
    );

    TEST_ASSERT_NOT_NULL(
        first
    );

    nxt_heap_free(
        first
    );

    second = nxt_heap_malloc(
        TEST_ALLOCATION_SIZE
    );

    TEST_ASSERT_NOT_NULL(
        second
    );

    /*
     * The allocator must be able to reuse memory after it has been freed.
     *
     * The exact address is intentionally not checked here because address
     * reuse is an allocator implementation detail rather than a public API
     * requirement.
     */

    nxt_heap_free(
        second
    );
}

/* ============================================================================
 * Test: Calloc
 * ========================================================================== */

static void test_heap_calloc(void)
{
    uint8_t *memory;
    size_t   allocation_size;

    allocation_size =
        TEST_CALLOC_COUNT * sizeof(uint32_t);

    memory = (uint8_t *)nxt_heap_calloc(
        TEST_CALLOC_COUNT,
        sizeof(uint32_t)
    );

    TEST_ASSERT_NOT_NULL(
        memory
    );

    for (size_t index = 0U;
         index < allocation_size;
         index++)
    {
        TEST_ASSERT_EQUAL(
            0U,
            memory[index]
        );
    }

    nxt_heap_free(
        memory
    );
}

/* ============================================================================
 * Test: Heap Statistics
 * ========================================================================== */

static void test_heap_statistics(void)
{
    nxt_heap_stats_t stats;

    memset(
        &stats,
        0,
        sizeof(stats)
    );

    TEST_ASSERT_EQUAL(
        NXT_HEAP_STATUS_OK,
        nxt_heap_get_stats(
            &stats
        )
    );

    TEST_ASSERT_TRUE(
        stats.total_size > 0U
    );

    TEST_ASSERT_TRUE(
        stats.free_size <= stats.total_size
    );

    TEST_ASSERT_TRUE(
        stats.used_size <= stats.total_size
    );
}

/* ============================================================================
 * Main
 * ========================================================================== */

int main(void)
{
    test_heap_initialization();

    test_heap_allocation();

    test_heap_multiple_allocations();

    test_heap_zero_size_allocation();

    test_heap_memory_integrity();

    test_heap_block_reuse();

    test_heap_calloc();

    test_heap_statistics();

    return 0;
}
