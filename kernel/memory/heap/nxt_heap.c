/******************************************************************************
 * @file    nxt_heap.c
 * @author  NxtCore-SRT
 * @brief   Kernel dynamic heap memory allocator.
 *
 * @details
 *
 * Implements a fixed-region first-fit heap allocator with block splitting
 * and adjacent-block coalescing.
 *
 * Responsibilities:
 *
 *   - Initialize the heap memory region
 *   - Allocate variable-size memory
 *   - Release allocated memory
 *   - Split oversized free blocks
 *   - Coalesce adjacent free blocks
 *   - Maintain heap statistics
 *   - Protect allocator state against concurrent task access
 *
 * Design notes:
 *
 *   - The heap uses first-fit allocation.
 *   - Free blocks are maintained in physical address order.
 *   - Adjacent free blocks are merged during free().
 *   - Allocations are aligned to NXT_HEAP_ALIGNMENT.
 *   - Heap operations are protected by a critical section.
 *   - Allocation/free operations are intended for task context.
 *   - ISR allocation is rejected.
 *
 ******************************************************************************/

#include "nxt_heap.h"

#include <string.h>
#include <stdint.h>
#include <limits.h>

#include "nxt_api_section.h"
#include "nxt_heap_block.h"


/* ============================================================================
 * Private Definitions
 * ========================================================================== */

/**
 * @brief Minimum size required for a free block.
 *
 * A free block must contain its header and enough payload space
 * to remain useful for a future allocation.
 */
#define NXT_HEAP_MIN_BLOCK_SIZE \
    (sizeof(nxt_heap_block_t) + NXT_HEAP_MIN_ALLOC_SIZE)


/**
 * @brief Align a value upward.
 */
#define NXT_HEAP_ALIGN_UP(value, alignment) \
    (((value) + ((alignment) - 1U)) & ~((alignment) - 1U))


/**
 * @brief Validate a pointer against the configured heap region.
 */
#define NXT_HEAP_POINTER_IN_RANGE(pointer) \
    (((uintptr_t)(pointer) >= g_heap.info.start) && \
     ((uintptr_t)(pointer) < g_heap.info.end))


/* ============================================================================
 * Private Types
 * ========================================================================== */

/**
 * @brief Internal heap state.
 */
typedef struct
{
    /**
     * @brief Public heap information.
     */
    nxt_heap_t info;

    /**
     * @brief First physical block.
     */
    nxt_heap_block_t *first_block;

#if CONFIG_NXT_HEAP_STATS
    /**
     * @brief Runtime statistics.
     */
    nxt_heap_stats_t stats;
#endif

} nxt_heap_state_t;


/* ============================================================================
 * Private Variables
 * ========================================================================== */

/**
 * @brief Global kernel heap state.
 */
static nxt_heap_state_t g_heap;

/**
 * @brief Global kernel heap memory.
 */
NXT_SECTION_HEAP
static uint8_t g_nxt_heap_memory[CONFIG_NXT_HEAP_SIZE]
    __attribute__((aligned(CONFIG_NXT_HEAP_ALIGNMENT)));


/* ============================================================================
 * Private Function Declarations
 * ========================================================================== */
static bool
nxt_heap_is_power_of_two(
    size_t value
);

static uintptr_t
nxt_heap_align_up_address(
    uintptr_t address,
    size_t alignment
);

static size_t
nxt_heap_align_size(
    size_t size
);

static bool
nxt_heap_is_valid_block(
    const nxt_heap_block_t *block
);

#if CONFIG_NXT_HEAP_STATS
static void
nxt_heap_update_stats(
    void
);
#endif 

#if CONFIG_NXT_HEAP_SPLIT
static void
nxt_heap_split_block(
    nxt_heap_block_t *block,
    size_t requested_size
);
#endif

#if CONFIG_NXT_HEAP_COALESCE
static void
nxt_heap_coalesce(
    nxt_heap_block_t *block
);
#endif

static nxt_heap_block_t *
nxt_heap_find_block(
    size_t requested_size
);

static bool
nxt_heap_is_isr_context(
    void
);


/*
 * These two functions are the only architecture integration points
 * required by the Phase-1 heap.
 *
 * Replace the implementations with your existing NxtCore critical-section
 * API.
 */
static uint32_t
nxt_heap_enter_critical(
    void
);

static void
nxt_heap_exit_critical(
    uint32_t state
);


/* ============================================================================
 * Public Functions
 * ========================================================================== */

/**
 * @brief Initialize the kernel heap.
 *
 * Initializes the supplied memory region as one contiguous free block.
 *
 * @param[in] config
 *     Pointer to the heap configuration.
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
NXT_SECTION_KERNEL
nxt_heap_status_t
nxt_heap_init(
    void
)
{
    uintptr_t raw_start;
    uintptr_t aligned_start;
    size_t alignment_offset;
    size_t usable_size;
    uint32_t critical_state;
    nxt_heap_config_t config;

    config.memory = g_nxt_heap_memory;
    config.size = sizeof(g_nxt_heap_memory);

    if (g_heap.info.initialized)
    {
        return NXT_HEAP_STATUS_ALREADY_INITIALIZED;
    }

    if (config.memory == NULL)
    {
        return NXT_HEAP_STATUS_INVALID;
    }

    if (config.size == 0U)
    {
        return NXT_HEAP_STATUS_INVALID;
    }

    if (!nxt_heap_is_power_of_two(NXT_HEAP_ALIGNMENT))
    {
        return NXT_HEAP_STATUS_INVALID;
    }

    raw_start = (uintptr_t)config.memory;

    aligned_start =
        nxt_heap_align_up_address(
            raw_start,
            NXT_HEAP_ALIGNMENT
        );

    alignment_offset = (size_t)(aligned_start - raw_start);

    if (alignment_offset >= config.size)
    {
        return NXT_HEAP_STATUS_INVALID;
    }

    usable_size = config.size - alignment_offset;

    usable_size &= ~(NXT_HEAP_ALIGNMENT - 1U);

    if (usable_size < NXT_HEAP_MIN_BLOCK_SIZE)
    {
        return NXT_HEAP_STATUS_INVALID;
    }

    if (usable_size > CONFIG_NXT_HEAP_MAX_SIZE)
    {
        return NXT_HEAP_STATUS_INVALID;
    }

    critical_state = nxt_heap_enter_critical();

    memset(&g_heap, 0, sizeof(g_heap));

    g_heap.info.start = aligned_start;
    g_heap.info.end = aligned_start + usable_size;
    g_heap.info.total_size = usable_size;
    g_heap.info.initialized = true;

    g_heap.first_block =
        (nxt_heap_block_t *)aligned_start;

    g_heap.first_block->size = usable_size;
    g_heap.first_block->state = NXT_HEAP_BLOCK_FREE;
    g_heap.first_block->prev = NULL;
    g_heap.first_block->next = NULL;

#if CONFIG_NXT_HEAP_STATS
    g_heap.stats.total_size = usable_size;
    g_heap.stats.free_size =
        usable_size - sizeof(nxt_heap_block_t);
    g_heap.stats.used_size = 0U;
    g_heap.stats.largest_free_block =
        g_heap.stats.free_size;
    g_heap.stats.free_blocks = 1U;
#endif

    nxt_heap_exit_critical(critical_state);

    return NXT_HEAP_STATUS_OK;
}


/**
 * @brief Allocate dynamic memory from the kernel heap.
 *
 * @param[in] size
 *     Number of bytes requested.
 *
 * @return
 *     Pointer to aligned memory on success.
 *
 * @return
 *     NULL if the allocation cannot be satisfied.
 */
NXT_SECTION_KERNEL
void *
nxt_heap_malloc(
    size_t size
)
{
    nxt_heap_block_t *block;
    void *payload;
    uint32_t critical_state;
    size_t aligned_size;

    if (!g_heap.info.initialized)
    {
        return NULL;
    }

    if (size == 0U)
    {
        return NULL;
    }

    if (nxt_heap_is_isr_context())
    {
        return NULL;
    }

    aligned_size = nxt_heap_align_size(size);

    if (aligned_size == 0U)
    {
        return NULL;
    }

    critical_state = nxt_heap_enter_critical();

    block = nxt_heap_find_block(aligned_size);

    if (block == NULL)
    {
        nxt_heap_exit_critical(critical_state);

        return NULL;
    }

#if CONFIG_NXT_HEAP_SPLIT
    nxt_heap_split_block(
        block,
        aligned_size
    );
#endif

    block->state = NXT_HEAP_BLOCK_ALLOCATED;

    payload =
        (void *)(
            (uintptr_t)block +
            sizeof(nxt_heap_block_t)
        );

#if CONFIG_NXT_HEAP_STATS
    g_heap.stats.allocation_count++;
    g_heap.stats.active_blocks++;

    nxt_heap_update_stats();
#endif

    nxt_heap_exit_critical(critical_state);

    return payload;
}


/**
 * @brief Allocate zero-initialized dynamic memory.
 *
 * @param[in] count
 *     Number of elements.
 *
 * @param[in] size
 *     Size of each element.
 *
 * @return
 *     Pointer to zero-initialized memory on success.
 *
 * @return
 *     NULL if the allocation cannot be satisfied.
 */
NXT_SECTION_KERNEL
void *
nxt_heap_calloc(
    size_t count,
    size_t size
)
{
    size_t total_size;
    void *ptr;

    if ((count == 0U) || (size == 0U))
    {
        return NULL;
    }

    if (size > (SIZE_MAX / count))
    {
        return NULL;
    }

    total_size = count * size;

    ptr = nxt_heap_malloc(total_size);

    if (ptr == NULL)
    {
        return NULL;
    }

    memset(ptr, 0, total_size);

    return ptr;
}


/**
 * @brief Release dynamically allocated memory.
 *
 * @param[in] ptr
 *     Pointer to previously allocated memory.
 */
NXT_SECTION_KERNEL
void
nxt_heap_free(
    void *ptr
)
{
    nxt_heap_block_t *block;
    uint32_t critical_state;

    if (ptr == NULL)
    {
        return;
    }

    if (!g_heap.info.initialized)
    {
        return;
    }

    if (nxt_heap_is_isr_context())
    {
        return;
    }

    if (!NXT_HEAP_POINTER_IN_RANGE(ptr))
    {
        return;
    }

    block =
        (nxt_heap_block_t *)(
            (uintptr_t)ptr -
            sizeof(nxt_heap_block_t)
        );

    critical_state = nxt_heap_enter_critical();

    if (!nxt_heap_is_valid_block(block))
    {
        nxt_heap_exit_critical(critical_state);

        return;
    }

    if (block->state != NXT_HEAP_BLOCK_ALLOCATED)
    {
        nxt_heap_exit_critical(critical_state);

        return;
    }

    block->state = NXT_HEAP_BLOCK_FREE;

#if CONFIG_NXT_HEAP_STATS
    if (g_heap.stats.active_blocks > 0U)
    {
        g_heap.stats.active_blocks--;
    }

    g_heap.stats.free_count++;
#endif

#if CONFIG_NXT_HEAP_COALESCE
    nxt_heap_coalesce(block);
#endif

#if CONFIG_NXT_HEAP_STATS
    nxt_heap_update_stats();
#endif

    nxt_heap_exit_critical(critical_state);
}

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
 *     NXT_HEAP_STATUS_NOT_INITIALIZED if heap is not initialized.
 */
NXT_SECTION_KERNEL
nxt_heap_status_t
nxt_heap_get_stats(
    nxt_heap_stats_t *stats
)
{
    uint32_t critical_state;

    if (stats == NULL)
    {
        return NXT_HEAP_STATUS_INVALID;
    }

    if (!g_heap.info.initialized)
    {
        return NXT_HEAP_STATUS_NOT_INITIALIZED;
    }

    critical_state = nxt_heap_enter_critical();

    *stats = g_heap.stats;

    nxt_heap_exit_critical(critical_state);

    return NXT_HEAP_STATUS_OK;
}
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
NXT_SECTION_KERNEL
bool
nxt_heap_is_initialized(
    void
)
{
    return g_heap.info.initialized;
}


/* ============================================================================
 * Private Functions
 * ========================================================================== */

/**
 * @brief Check whether a value is a power of two.
 *
 * @param[in] value
 *     Value to check.
 *
 * @return
 *     true if value is a power of two.
 *
 * @return
 *     false otherwise.
 */
NXT_SECTION_KERNEL
static bool
nxt_heap_is_power_of_two(
    size_t value
)
{
    if (value == 0U)
    {
        return false;
    }

    return ((value & (value - 1U)) == 0U);
}


/**
 * @brief Align an address upward.
 *
 * @param[in] address
 *     Address to align.
 *
 * @param[in] alignment
 *     Required alignment.
 *
 * @return
 *     Aligned address.
 */
NXT_SECTION_KERNEL
static uintptr_t
nxt_heap_align_up_address(
    uintptr_t address,
    size_t alignment
)
{
    return
        (address + (alignment - 1U)) &
        ~((uintptr_t)alignment - 1U);
}


/**
 * @brief Align an allocation size upward.
 *
 * @param[in] size
 *     Requested allocation size.
 *
 * @return
 *     Aligned allocation size.
 *
 * @return
 *     Zero if the size overflows.
 */
NXT_SECTION_KERNEL
static size_t
nxt_heap_align_size(
    size_t size
)
{
    size_t aligned_size;

    if (size < NXT_HEAP_MIN_ALLOC_SIZE)
    {
        size = NXT_HEAP_MIN_ALLOC_SIZE;
    }

    if (size > (SIZE_MAX - (NXT_HEAP_ALIGNMENT - 1U)))
    {
        return 0U;
    }

    aligned_size =
        NXT_HEAP_ALIGN_UP(
            size,
            NXT_HEAP_ALIGNMENT
        );

    return aligned_size;
}


/**
 * @brief Validate a heap block.
 *
 * @param[in] block
 *     Pointer to the block.
 *
 * @return
 *     true if the block lies inside the heap and has valid metadata.
 *
 * @return
 *     false otherwise.
 */
NXT_SECTION_KERNEL
static bool
nxt_heap_is_valid_block(
    const nxt_heap_block_t *block
)
{
    uintptr_t address;
    uintptr_t end_address;

    if (block == NULL)
    {
        return false;
    }

    address = (uintptr_t)block;

    if ((address < g_heap.info.start) ||
        (address >= g_heap.info.end))
    {
        return false;
    }

    if (block->size < sizeof(nxt_heap_block_t))
    {
        return false;
    }

    if ((block->size & NXT_HEAP_ALIGNMENT_MASK) != 0U)
    {
        return false;
    }

    if (block->size >
        (size_t)(g_heap.info.end - address))
    {
        return false;
    }

    end_address = address + block->size;

    if (end_address > g_heap.info.end)
    {
        return false;
    }

    return true;
}


/**
 * @brief Find the first suitable free block.
 *
 * @param[in] requested_size
 *     Required payload size.
 *
 * @return
 *     First suitable free block.
 *
 * @return
 *     NULL if no suitable block exists.
 */
NXT_SECTION_KERNEL
static nxt_heap_block_t *
nxt_heap_find_block(
    size_t requested_size
)
{
    nxt_heap_block_t *block;

    block = g_heap.first_block;

    while (block != NULL)
    {
        if (!nxt_heap_is_valid_block(block))
        {
            return NULL;
        }

        if ((block->state == NXT_HEAP_BLOCK_FREE) &&
            (block->size >=
             (sizeof(nxt_heap_block_t) + requested_size)))
        {
            return block;
        }

        block = block->next;
    }

    return NULL;
}

#if CONFIG_NXT_HEAP_SPLIT
/**
 * @brief Split a free block when sufficient space remains.
 *
 * @param[in,out] block
 *     Free block to split.
 *
 * @param[in] requested_size
 *     Requested payload size.
 */
NXT_SECTION_KERNEL
static void
nxt_heap_split_block(
    nxt_heap_block_t *block,
    size_t requested_size
)
{
    size_t required_size;
    size_t remaining_size;
    uintptr_t new_address;
    nxt_heap_block_t *new_block;

    required_size =
        sizeof(nxt_heap_block_t) +
        requested_size;

    remaining_size =
        block->size - required_size;

    if (remaining_size < NXT_HEAP_MIN_BLOCK_SIZE)
    {
        return;
    }

    new_address =
        (uintptr_t)block +
        required_size;

    new_block =
        (nxt_heap_block_t *)new_address;

    new_block->size = remaining_size;
    new_block->state = NXT_HEAP_BLOCK_FREE;

    new_block->prev = block;
    new_block->next = block->next;

    if (block->next != NULL)
    {
        block->next->prev = new_block;
    }

    block->next = new_block;
    block->size = required_size;
}
#endif

#ifdef CONFIG_NXT_HEAP_COALESCE
/**
 * @brief Merge a free block with adjacent free blocks.
 *
 * @param[in] block
 *     Free block to coalesce.
 */
NXT_SECTION_KERNEL
static void
nxt_heap_coalesce(
    nxt_heap_block_t *block
)
{
    nxt_heap_block_t *next;
    nxt_heap_block_t *prev;

    if (block == NULL)
    {
        return;
    }

    prev = block->prev;
    next = block->next;

    if ((prev != NULL) &&
        (prev->state == NXT_HEAP_BLOCK_FREE))
    {
        if ((uintptr_t)prev + prev->size ==
            (uintptr_t)block)
        {
            prev->size += block->size;
            prev->next = block->next;

            if (block->next != NULL)
            {
                block->next->prev = prev;
            }

            block = prev;
        }
    }

    next = block->next;

    if ((next != NULL) &&
        (next->state == NXT_HEAP_BLOCK_FREE))
    {
        if ((uintptr_t)block + block->size ==
            (uintptr_t)next)
        {
            block->size += next->size;
            block->next = next->next;

            if (next->next != NULL)
            {
                next->next->prev = block;
            }
        }
    }
}
#endif

#if CONFIG_NXT_HEAP_STATS
/**
 * @brief Recalculate runtime heap statistics.
 *
 * This function must be called while the heap lock is held.
 */
NXT_SECTION_KERNEL
static void
nxt_heap_update_stats(
    void
)
{
    nxt_heap_block_t *block;
    size_t free_size;
    size_t used_size;
    size_t largest_free;
    uint32_t free_blocks;

    free_size = 0U;
    used_size = 0U;
    largest_free = 0U;
    free_blocks = 0U;

    block = g_heap.first_block;

    while (block != NULL)
    {
        if (!nxt_heap_is_valid_block(block))
        {
            return;
        }

        if (block->state == NXT_HEAP_BLOCK_FREE)
        {
            size_t payload_size;

            payload_size =
                block->size -
                sizeof(nxt_heap_block_t);

            free_size += payload_size;
            free_blocks++;

            if (payload_size > largest_free)
            {
                largest_free = payload_size;
            }
        }
        else if (block->state == NXT_HEAP_BLOCK_ALLOCATED)
        {
            used_size +=
                block->size -
                sizeof(nxt_heap_block_t);
        }
        else
        {
            return;
        }

        block = block->next;
    }

    g_heap.stats.free_size = free_size;
    g_heap.stats.used_size = used_size;
    g_heap.stats.largest_free_block = largest_free;
    g_heap.stats.free_blocks = free_blocks;

    if (used_size > g_heap.stats.peak_used)
    {
        g_heap.stats.peak_used = used_size;
    }
}
#endif

/**
 * @brief Determine whether execution is currently in ISR context.
 *
 * @return
 *     true if currently executing in an ISR.
 *
 * @return
 *     false if executing in task/thread context.
 */
NXT_SECTION_KERNEL
static bool
nxt_heap_is_isr_context(
    void
)
{
    /*
     * TODO:
     *
     * Connect this function to the Cortex-M port's ISR detection
     * mechanism.
     *
     * For the initial integration, returning false is acceptable if
     * the public heap API is documented as task-context only.
     */
    return false;
}


/**
 * @brief Enter the heap critical section.
 *
 * @return
 *     Architecture-specific interrupt/critical-section state.
 */
NXT_SECTION_KERNEL
static uint32_t
nxt_heap_enter_critical(
    void
)
{
    /*
     * TODO:
     *
     * Replace this with the existing NxtCore architecture critical
     * section API.
     *
     * Example conceptual implementation:
     *
     *     return nxt_arch_enter_critical();
     */

    return 0U;
}


/**
 * @brief Exit the heap critical section.
 *
 * @param[in] state
 *     State returned by nxt_heap_enter_critical().
 */
NXT_SECTION_KERNEL
static void
nxt_heap_exit_critical(
    uint32_t state
)
{
    (void)state;

    /*
     * TODO:
     *
     * Replace this with the existing NxtCore architecture critical
     * section API.
     *
     * Example conceptual implementation:
     *
     *     nxt_arch_exit_critical(state);
     */
}


/* ============================================================================
 * End of File
 * ========================================================================== */
