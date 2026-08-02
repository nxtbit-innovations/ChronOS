/**
 ******************************************************************************
 * @file    nxt_event_flags.h
 * @author  NxtCore-SRT
 * @brief   Kernel event flags object.
 *
 * Event flags provide bit based task synchronization.
 *
 * A task can wait until one or more event bits are set.
 *
 * Features:
 *  - Bit based event notification
 *  - WAIT ANY support
 *  - WAIT ALL support
 *  - Wait queue
 *  - Timeout support
 *  - ISR safe flag set/clear
 *  - Auto clear support
 *
 * Future:
 *  - Multiple event groups
 *  - User mode event flags
 *  - Event chaining
 *
 ******************************************************************************
 */

#ifndef NXT_EVENT_FLAGS_H
#define NXT_EVENT_FLAGS_H


#ifdef __cplusplus
extern "C" {
#endif


/* ============================================================================
 * Includes
 * ==========================================================================*/

#include <stdint.h>
#include <stdbool.h>

#include "nxt_object.h"
#include "nxt_list.h"


/* ============================================================================
 * Event Flag Type
 * ==========================================================================*/
/**
 * @brief Event flag bit mask.
 *
 * Each bit represents an event condition.
 *
 * Example:
 *
 * BIT0 -> UART_RX_READY
 * BIT1 -> SENSOR_READY
 * BIT2 -> NETWORK_CONNECTED
 */
typedef uint32_t nxt_event_flags_bits_t;


/* ============================================================================
 * Event Wait Options
 * ==========================================================================*/

/*
 * Wait condition
 */
#define NXT_EVENT_WAIT_ANY          (0x00000001UL)
#define NXT_EVENT_WAIT_ALL          (0x00000002UL)

/*
 * Flag clear behaviour
 */
#define NXT_EVENT_AUTO_CLEAR        (0x00000010UL)
#define NXT_EVENT_NO_CLEAR          (0x00000020UL)

/*
 * Wake behaviour
 */
#define NXT_EVENT_WAKE_ONE          (0x00000100UL)
#define NXT_EVENT_WAKE_ALL          (0x00000200UL)


/* ============================================================================
 * Event Flags Attributes
 * ==========================================================================*/

typedef struct
{
    uint32_t options;

} nxt_event_flags_attr_t;



/* ============================================================================
 * Event Flags Object
 * ==========================================================================*/

typedef struct
{
    /*
     *---------------------------------------------------------
     * Kernel object header
     *--------------------------------------------------------- */
    nxt_object_header_t obj_header;

    /*
     *---------------------------------------------------------
     * Current event flags
     *--------------------------------------------------------- */
    nxt_event_flags_bits_t flags;

    /*
     *---------------------------------------------------------
     * Event options
     *--------------------------------------------------------- */
    uint32_t options;

    /*
     *---------------------------------------------------------
     * Waiting task list
     *--------------------------------------------------------- */
    nxt_list_t wait_list;


} nxt_event_flags_t;



/* ============================================================================
 * Internal Kernel API
 * ==========================================================================*/


/**
 * @brief Initialize an event flags object.
 *
 * @param event Pointer to event flags object.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t __nxt_internal_event_flags_init(
        nxt_event_flags_t *event);

/**
 * @brief Delete an event flags object.
 *
 * Releases the event flags object.
 */
nxt_kernel_status_t __nxt_internal_event_flags_delete(
        nxt_event_flags_t *event);


/**
 * @brief Set event flags.
 *
 * Can be called from ISR context.
 *
 * Sets the specified bits and wakes
 * waiting tasks if conditions are satisfied.
 *
 * @param event Pointer to event flags object.
 * @param flags Bits to set.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t __nxt_internal_event_flags_set(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t flags);



/**
 * @brief Clear event flags.
 *
 * Clears the specified bits.
 *
 * @param event Pointer to event flags object.
 * @param flags Bits to clear.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t __nxt_internal_event_flags_clear(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t flags);



/**
 * @brief Get current event flags.
 *
 * @param event Pointer to event flags object.
 * @param flags Pointer to store current flags.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t __nxt_internal_event_flags_get(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t *flags);



/**
 * @brief Wait for event flags.
 *
 * Blocks current task until event
 * condition becomes true.
 *
 * @param event Pointer to event flags object.
 * @param requested Requested event bits.
 * @param option Wait and clear options.
 * @param timeout Timeout ticks.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t __nxt_internal_event_flags_wait(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t requested,
        uint32_t option,
        uint32_t timeout);



#ifdef __cplusplus
}
#endif


#endif /* NXT_EVENT_FLAGS_H */