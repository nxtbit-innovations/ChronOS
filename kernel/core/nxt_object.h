/**
 * ============================================================================
 * @file    nxt_object.h
 * @brief   NxtCore-SRT Kernel Object Infrastructure
 * ============================================================================
 *
 * Every kernel object begins with an object header.
 *
 * This provides:
 *
 *  - Runtime object validation
 *  - Object type identification
 *  - Unique object IDs
 *  - Object names
 *  - Future security ownership
 *  - Future capability permissions
 *  - Future kernel object enumeration
 *
 * All kernel objects shall embed this header as their FIRST member.
 *
 * Example:
 *
 * typedef struct
 * {
 *     nxt_object_header_t object;
 *
 *     ...
 * } nxt_mutex_t;
 *
 * ============================================================================
 */

#ifndef NXT_OBJECT_H
#define NXT_OBJECT_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include "nxt_kernel_status.h"
#include "nxt_list.h"

/* ============================================================================
 * CONFIGURATION
 * ============================================================================
 */

#define NXT_OBJECT_MAGIC        (0x4E58544FUL)     /* "NXTO" */

#ifndef NXT_OBJECT_NAME_MAX_LEN
#define NXT_OBJECT_NAME_MAX_LEN 16u
#endif
/* ============================================================================
 * OBJECT TYPES
 * ============================================================================
 */

typedef enum
{
    NXT_OBJECT_NONE = 0,

    /* Kernel */
    NXT_OBJECT_TASK,
    NXT_OBJECT_MUTEX,
    NXT_OBJECT_SEMAPHORE,
    NXT_OBJECT_EVENT_FLAGS,
    NXT_OBJECT_QUEUE,
    NXT_OBJECT_TIMER,
    NXT_OBJECT_MEMORY_POOL,
    NXT_OBJECT_MAILBOX,

    /* Future */
    NXT_OBJECT_MESSAGE_QUEUE,
    NXT_OBJECT_STREAM_BUFFER,
    NXT_OBJECT_DEVICE,

} nxt_object_type_t;

/* ============================================================================
 * OBJECT FLAGS
 * ============================================================================
 */

typedef enum
{
    NXT_OBJECT_FLAG_NONE       = 0,

    NXT_OBJECT_FLAG_STATIC     = (1u << 0),
    NXT_OBJECT_FLAG_DYNAMIC    = (1u << 1),

    NXT_OBJECT_FLAG_KERNEL     = (1u << 2),

    NXT_OBJECT_FLAG_DELETED    = (1u << 3),

} nxt_object_flags_t;

/* ============================================================================
 * OBJECT HEADER
 * ============================================================================
 */

typedef struct
{
    /* Runtime validation */
    uint32_t magic;

    /* Object type */
    uint16_t type;

    /* Object flags */
    uint16_t flags;

    /* Unique kernel object ID */
    uint32_t id;

    /* Object name */
    uint8_t name[NXT_OBJECT_NAME_MAX_LEN];

    /* Future owner (task/process) */
    void *owner;

    /* Privilege */
    uint32_t privilege;

    /* Future capability/permission mask */
    uint32_t permissions;

    /* This is only for linking the object into a list */
    nxt_list_node_t registry_node;

} nxt_object_header_t;

/* ============================================================================
 * OBJECT SYSTEM
 * ============================================================================
 */

/**
 * @brief Initialize the global object registry.
 *
 * Must be called once during kernel initialization.
 */
void nxt_object_system_init(void);

/* ============================================================================
 * OBJECT LIFECYCLE
 * ============================================================================
 */
/**
 * Initialize an object header.
 */
nxt_kernel_status_t  nxt_object_init(
    nxt_object_header_t *object,
    nxt_object_type_t type,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags);

/**
 * Register an initialized kernel object.
 */
nxt_kernel_status_t nxt_object_register(
    nxt_object_header_t *object);

/**
 * Remove an object from the global object registry.
 */
nxt_kernel_status_t nxt_object_unregister(
    nxt_object_header_t *object);

/**
 * Set object name
 */
nxt_kernel_status_t nxt_object_set_name(
    nxt_object_header_t *object,
    const char *name);

/**
 * Validate object.
 */
nxt_kernel_status_t nxt_object_is_valid(
    const nxt_object_header_t *object,
          nxt_object_type_t type);

/**
 * Destroy object.
 */
nxt_kernel_status_t  nxt_object_destroy(
    nxt_object_header_t *object);

/**
 * Find an object by its unique ID.
 */
nxt_object_header_t *nxt_object_find(
    uint32_t id);


/**
 * Returns object ID.
 */
nxt_kernel_status_t nxt_object_get_id(
    const nxt_object_header_t *object,
    uint32_t *id_out);

/**
 * Set the owning task or kernel context for an object.
 */
nxt_kernel_status_t nxt_object_set_owner(
    nxt_object_header_t *object,
    void *owner);

/**
 * Check whether the current context owns the object.
 */
bool nxt_object_is_owned_by(
    const nxt_object_header_t *object,
    const void *owner);

/**
 * Get the first registered object of a given type.
 */
nxt_object_header_t *nxt_object_get_first(
    nxt_object_type_t type);


/**
 * Get the next registered object of a given type.
 */
nxt_object_header_t *nxt_object_get_next(
    const nxt_object_header_t *current,
    nxt_object_type_t type);

#ifdef __cplusplus
}
#endif

#endif