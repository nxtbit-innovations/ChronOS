/******************************************************************************
 * @file    nxt_event_flags.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Internal kernel event-flags synchronization interface.
 *
 * @details
 * Event flags provide 32 independent synchronization bits. A task can test
 * for any or all requested bits, optionally consume matched bits, and block
 * on the object's FIFO wait list until a setter or timeout makes it ready.
 *
 * Each object contains kernel metadata, the current bit mask, object-wide wake
 * options, and an intrusive list of waiting task control blocks.
 *
 * @note
 * Initialization fixes the object wake policy to NXT_EVENT_WAKE_ONE. Wait
 * callers supply only match and clear behavior through @p option.
 *
 * @warning
 * These are privileged internal functions. Setting flags invokes scheduler
 * evaluation after leaving its critical section, and no explicit interrupt-
 * context validation is performed.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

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
 * Each set bit represents an independently defined application or kernel event.
 */
typedef uint32_t nxt_event_flags_bits_t;


/* ============================================================================
 * Event Wait Options
 * ==========================================================================*/

/** @brief Completes a wait when at least one requested bit is set. */
#define NXT_EVENT_WAIT_ANY          (0x00000001UL)

/** @brief Completes a wait only when every requested bit is set. */
#define NXT_EVENT_WAIT_ALL          (0x00000002UL)

/** @brief Clears the bits matched by a successful wait. */
#define NXT_EVENT_AUTO_CLEAR        (0x00000010UL)

/** @brief Documents that matched bits should be preserved. */
#define NXT_EVENT_NO_CLEAR          (0x00000020UL)

/** @brief Stops waiter scanning after the first satisfied task. */
#define NXT_EVENT_WAKE_ONE          (0x00000100UL)

/**
 * @brief Indicates that all satisfied waiters may be awakened.
 * @note Current code implements this by the absence of WAKE_ONE; it does not
 *       test the WAKE_ALL bit directly.
 */
#define NXT_EVENT_WAKE_ALL          (0x00000200UL)


/* ============================================================================
 * Event Flags Attributes
 * ==========================================================================*/

/**
 * @brief Event-flags creation attributes reserved for future configuration.
 * @note No current initialization API accepts this structure.
 */
typedef struct
{
    uint32_t options; /**< Proposed object-wide option bit mask. */

} nxt_event_flags_attr_t;



/* ============================================================================
 * Event Flags Object
 * ==========================================================================*/

/** @brief Kernel event-flags object and its FIFO waiter registry. */
typedef struct
{
    /*
     *---------------------------------------------------------
     * Kernel object header
     *--------------------------------------------------------- */
    nxt_object_header_t obj_header; /**< Common validation and registry metadata. */

    /*
     *---------------------------------------------------------
     * Current event flags
     *--------------------------------------------------------- */
    nxt_event_flags_bits_t flags; /**< Currently set event bits. */

    /*
     *---------------------------------------------------------
     * Event options
     *--------------------------------------------------------- */
    uint32_t options; /**< Object-wide wake policy; initialized to WAKE_ONE. */

    /*
     *---------------------------------------------------------
     * Waiting task list
     *--------------------------------------------------------- */
    nxt_list_t wait_list; /**< FIFO list of TCB wait_node members. */


} nxt_event_flags_t;



/* ============================================================================
 * Internal Kernel API
 * ==========================================================================*/


/**
 * @brief Initializes and registers an event-flags object.
 *
 * @param[out] event Caller-owned object storage to initialize.
 *
 * @retval NXT_KERNEL_OK Object initialized and registered.
 * @retval NXT_KERNEL_NULL_PTR @p event is NULL.
 * @return An object initialization or registration error.
 *
 * @post Flags are clear, the wait list is empty, and object options are
 *       WAIT_ANY, AUTO_CLEAR, and WAKE_ONE.
 */
nxt_kernel_status_t __nxt_internal_event_flags_init(
        nxt_event_flags_t *event);

/**
 * @brief Wakes all waiters, unregisters, and invalidates an event object.
 *
 * @param[in,out] event Event-flags object to delete.
 * @retval NXT_KERNEL_OK Waiters readied and object unregistered.
 * @retval NXT_KERNEL_BAD_OBJECT Object header fails validation.
 * @return An error from nxt_object_unregister().
 *
 * @note Waiting tasks receive NXT_KERNEL_OK; their requested bits are not
 *       satisfied and pending_syscall pointers are not cleared here.
 * @warning If unregistering fails, the current implementation returns without
 *          leaving its critical section.
 */
nxt_kernel_status_t __nxt_internal_event_flags_delete(
        nxt_event_flags_t *event);


/**
 * @brief Set event flags.
 *
 * @param[in,out] event Event-flags object to modify.
 * @param[in] flags Bits to set; zero is accepted as a no-op.
 * @retval NXT_KERNEL_OK Bits applied and eligible waiters processed.
 * @retval NXT_KERNEL_BAD_OBJECT Object header fails validation.
 *
 * @details
 * Scans waiters in list order. Each satisfied waiter's matched mask is stored
 * in its TCB, auto-clear is applied before continuing, its timeout is removed,
 * and the task becomes READY. With the default object options, only the first
 * satisfied waiter is woken. Scheduler evaluation occurs after interrupts are
 * restored.
 *
 * @warning No explicit ISR-context check is made.
 */
nxt_kernel_status_t __nxt_internal_event_flags_set(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t flags);



/**
 * @brief Clear event flags.
 *
 * Clears the specified bits.
 *
 * @param[in,out] event Event-flags object to modify.
 * @param[in] flags Bits to clear; zero is accepted as a no-op.
 *
 * @retval NXT_KERNEL_OK Bits cleared.
 * @retval NXT_KERNEL_BAD_OBJECT Object header fails validation.
 */
nxt_kernel_status_t __nxt_internal_event_flags_clear(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t flags);



/**
 * @brief Get current event flags.
 *
 * @param[in] event Event-flags object to query.
 * @param[out] flags Destination for the current bit mask.
 *
 * @retval NXT_KERNEL_OK Current mask copied.
 * @retval NXT_KERNEL_BAD_OBJECT Object header fails validation.
 * @retval NXT_KERNEL_NULL_PTR @p flags is NULL.
 * @warning The current read is not enclosed in a critical section.
 */
nxt_kernel_status_t __nxt_internal_event_flags_get(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t *flags);



/**
 * @brief Wait for event flags.
 *
 * Returns immediately if the condition already matches; otherwise appends the
 * current task to the object's wait list and blocks it until set or timeout.
 *
 * @param[in,out] event Event-flags object on which to wait.
 * @param[in] requested Nonzero mask of requested event bits.
 * @param[in] option WAIT_ALL or default WAIT_ANY behavior, optionally combined
 *                   with AUTO_CLEAR. NO_CLEAR is represented by not clearing.
 * @param[in] timeout Relative timeout ticks, or NXT_WAIT_FOREVER.
 *
 * @retval NXT_KERNEL_OK Condition was met or the task later woke successfully.
 * @retval NXT_KERNEL_BAD_OBJECT Object header fails validation.
 * @retval NXT_KERNEL_INVALID_PARAM @p requested is zero.
 * @retval NXT_KERNEL_INVALID_CONTEXT There is no current task.
 * @retval NXT_KERNEL_TIMEOUT Registered timeout expired.
 *
 * @note WAIT_ALL takes precedence when conflicting wait bits are supplied;
 *       otherwise WAIT_ANY semantics are used. Unknown option bits are ignored.
 * @warning A timeout of NXT_NO_WAIT still queues and blocks the task until the
 *          timeout manager processes the zero-tick entry.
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

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
