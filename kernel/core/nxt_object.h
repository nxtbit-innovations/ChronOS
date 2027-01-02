/******************************************************************************
 * @file    nxt_object.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Kernel object metadata, validation, ownership, and registry API.
 *
 * @details
 * Every registrable kernel object embeds nxt_object_header_t, normally as its
 * first member. The header supplies a validation magic value, type, flags,
 * monotonically assigned ID, name, access metadata, and registry linkage.
 *
 * The registry supports lookup and type-filtered iteration over live objects.
 * Object storage remains owned by the creating subsystem; registration does
 * not allocate or copy it.
 *
 * @note
 * A NULL owner is kernel-only unless trusted setup explicitly sets the shared
 * flag.
 *
 * @warning
 * Registry operations serialize individual mutations and reject duplicate
 * registration. Callers must serialize complete traversals and preserve the
 * lifetime of any returned object pointers.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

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

/** @brief Validation signature corresponding to the ASCII bytes "NXTO". */
#define NXT_OBJECT_MAGIC        (0x4E58544FUL)     /* "NXTO" */

#ifndef NXT_OBJECT_NAME_MAX_LEN
/** @brief Object-name storage capacity including the terminating null byte. */
#define NXT_OBJECT_NAME_MAX_LEN 16u
#endif
/* ============================================================================
 * OBJECT TYPES
 * ============================================================================
 */

/** @brief Kernel object classifications stored in object headers. */
typedef enum
{
    NXT_OBJECT_NONE = 0, /**< Invalid, absent, or destroyed object type. */

    /* Kernel */
    NXT_OBJECT_TASK, /**< Task control block. */
    NXT_OBJECT_MUTEX, /**< Mutex object. */
    NXT_OBJECT_SEMAPHORE, /**< Semaphore object. */
    NXT_OBJECT_EVENT_FLAGS, /**< Event-flags object. */
    NXT_OBJECT_QUEUE, /**< Queue object. */
    NXT_OBJECT_TIMER, /**< Software timer object. */
    NXT_OBJECT_MEMORY_POOL, /**< Memory-pool object. */
    NXT_OBJECT_MAILBOX, /**< Mailbox object. */

    /* Future */
    NXT_OBJECT_MESSAGE_QUEUE, /**< Reserved message-queue object type. */
    NXT_OBJECT_STREAM_BUFFER, /**< Registered byte-stream object type. */
    NXT_OBJECT_DEVICE, /**< Reserved device object type. */

} nxt_object_type_t;

/* ============================================================================
 * OBJECT FLAGS
 * ============================================================================
 */

/** @brief Object allocation, privilege, and lifecycle flags. */
typedef enum
{
    NXT_OBJECT_FLAG_NONE       = 0, /**< No object flags. */
    NXT_OBJECT_FLAG_STATIC     = (1u << 0), /**< Statically owned storage. */
    NXT_OBJECT_FLAG_DYNAMIC    = (1u << 1), /**< Dynamically owned storage. */
    NXT_OBJECT_FLAG_KERNEL     = (1u << 2), /**< Kernel-owned object. */
    NXT_OBJECT_FLAG_DELETED    = (1u << 3), /**< Object has been destroyed. */
    NXT_OBJECT_FLAG_SHARED     = (1u << 4), /**< Explicitly shared across tasks. */

} nxt_object_flags_t;

/* ============================================================================
 * OBJECT HEADER
 * ============================================================================
 */

/** @brief Common metadata embedded in each registered kernel object. */
typedef struct
{
    uint32_t magic; /**< NXT_OBJECT_MAGIC while the object is valid. */
    uint16_t type; /**< Value from nxt_object_type_t. */
    uint16_t flags; /**< Bitwise combination of nxt_object_flags_t. */
    uint32_t id; /**< ID assigned by nxt_object_init(). */
    uint8_t name[NXT_OBJECT_NAME_MAX_LEN]; /**< Null-terminated object name. */
    void *owner; /**< Owning task/context, or NULL for kernel-only access unless shared. */
    uint32_t privilege; /**< Required privilege metadata. */
    uint32_t permissions; /**< Capability/permission mask. */
    nxt_list_node_t registry_node; /**< Link in the global object registry. */

} nxt_object_header_t;

/* ============================================================================
 * OBJECT SYSTEM
 * ============================================================================
 */

/**
 * @brief Initializes the global object registry and resets ID allocation.
 *
 * @warning Calling this after objects have been registered loses the registry
 *          links and allows IDs to be reused.
 */
void nxt_object_system_init(void);

/**
 * @brief Revoke ownership grants before a task TCB can be reused.
 * @param[in] owner Task identity whose grants are revoked; NULL is ignored.
 * @note Shared objects retain their explicit sharing grant.
 */
void nxt_object_revoke_owner(const void *owner);

/**
 * @brief Check registry membership without reading caller-provided storage.
 * @param[in] object Candidate header address, or NULL.
 * @return true when the exact header is registered.
 */
bool nxt_object_is_registered(const nxt_object_header_t *object);

/* ============================================================================
 * OBJECT LIFECYCLE
 * ============================================================================
 */
/**
 * @brief Initializes object metadata and assigns a new ID.
 * @param[out] object Header storage to initialize.
 * @param[in] type Object classification to store without range validation.
 * @param[in] privilege Privilege metadata to store.
 * @param[in] permission Permission mask to store.
 * @param[in] flags Initial object flags.
 * @retval NXT_KERNEL_OK Header initialized.
 * @retval NXT_KERNEL_NULL_PTR @p object is NULL.
 * @note This initializes detached registry linkage but does not register the object.
 */
nxt_kernel_status_t  nxt_object_init(
    nxt_object_header_t *object,
    nxt_object_type_t type,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags);

/**
 * @brief Appends an initialized object to the global registry.
 * @param[in,out] object Object header to register.
 * @retval NXT_KERNEL_OK Object appended.
 * @retval NXT_KERNEL_NULL_PTR @p object is NULL.
 * @return A validation error from nxt_object_is_valid().
 * @retval NXT_KERNEL_BUSY The registry node is already linked.
 */
nxt_kernel_status_t nxt_object_register(
    nxt_object_header_t *object);

/**
 * @brief Removes an object's registry node from the global list.
 * @param[in,out] object Registered object header.
 * @retval NXT_KERNEL_OK Removal requested.
 * @retval NXT_KERNEL_NULL_PTR @p object is NULL.
 * @retval NXT_KERNEL_BAD_OBJECT The node is not owned by this registry.
 */
nxt_kernel_status_t nxt_object_unregister(
    nxt_object_header_t *object);

/**
 * @brief Copies a bounded, null-terminated name into an object header.
 * @param[in,out] object Object whose name is updated.
 * @param[in] name Source C string.
 * @retval NXT_KERNEL_OK Name copied, possibly truncated.
 * @retval NXT_KERNEL_NULL_PTR Either pointer is NULL.
 */
nxt_kernel_status_t nxt_object_set_name(
    nxt_object_header_t *object,
    const uint8_t *name);

/**
 * @brief Validates an object's magic, lifecycle, and exact type.
 * @param[in] object Object header to validate.
 * @param[in] type Required object type.
 * @retval NXT_KERNEL_OK Object passes all checks.
 * @retval NXT_KERNEL_NULL_PTR @p object is NULL.
 * @retval NXT_KERNEL_BAD_MAGIC Magic does not match NXT_OBJECT_MAGIC.
 * @retval NXT_KERNEL_INVALID_OBJECT Stored type is NXT_OBJECT_NONE.
 * @retval NXT_KERNEL_UNSUPPORTED_OP Deleted flag is set.
 * @retval NXT_KERNEL_INVALID_TYPE Stored type differs from @p type.
 */
nxt_kernel_status_t nxt_object_is_valid(
    const nxt_object_header_t *object,
          nxt_object_type_t type);

/**
 * @brief Unregisters and poisons an object header.
 * @param[in,out] object Registered object to destroy.
 * @retval NXT_KERNEL_OK Object unregistered and invalidated.
 * @retval NXT_KERNEL_NULL_PTR @p object is NULL.
 * @return A validation or unregister error.
 * @post On success, magic and permissions are zero, owner is NULL, type is
 *       NXT_OBJECT_NONE, and the deleted flag remains set.
 */
nxt_kernel_status_t  nxt_object_destroy(
    nxt_object_header_t *object);

/**
 * @brief Finds the first registered object with a matching ID.
 * @param[in] id Object ID to locate.
 * @return Matching object header, or NULL when no match exists.
 */
nxt_object_header_t *nxt_object_find(
    uint32_t id);


/**
 * @brief Validates an object and returns its assigned ID.
 * @param[in] object Object header to query.
 * @param[out] id_out Destination for the ID.
 * @retval NXT_KERNEL_OK ID written successfully.
 * @retval NXT_KERNEL_NULL_PTR Either pointer is NULL.
 * @return A validation error from nxt_object_is_valid().
 */
nxt_kernel_status_t nxt_object_get_id(
    const nxt_object_header_t *object,
    uint32_t *id_out);

/**
 * @brief Stores an owning task or context pointer without validation.
 * @param[in,out] object Object header to update.
 * @param[in] owner Owner identity, or NULL to reserve the object for kernel use.
 * @retval NXT_KERNEL_OK Owner stored.
 * @retval NXT_KERNEL_NULL_PTR @p object is NULL.
 */
nxt_kernel_status_t nxt_object_set_owner(
    nxt_object_header_t *object,
    void *owner);

/**
 * @brief Explicitly grant all non-kernel tasks access to an object.
 * @param[in,out] object Object header to mark shared.
 * @retval NXT_KERNEL_OK Sharing enabled.
 * @retval NXT_KERNEL_NULL_PTR @p object is NULL.
 * @warning Only trusted setup code should change sharing policy.
 */
nxt_kernel_status_t nxt_object_set_shared(nxt_object_header_t *object);

/**
 * @brief Tests whether a task owns the object or the object is shared.
 * @param[in] object Object header to query.
 * @param[in] owner Candidate owner identity, which may be NULL.
 * @retval true The owner matches or the object has explicit shared access.
 * @retval false Either pointer is NULL or the owners differ.
 */
bool nxt_object_is_owned_by(
    const nxt_object_header_t *object,
    const void *owner);

/**
 * @brief Returns the first registered object of an exact type.
 * @param[in] type Object type to find.
 * @return Matching header, or NULL when no object matches.
 */
nxt_object_header_t *nxt_object_get_first(
    nxt_object_type_t type);


/**
 * @brief Continues type-filtered traversal after a registered object.
 * @param[in] current Current registered object, or NULL.
 * @param[in] type Object type to find.
 * @return Next matching header, or NULL at the end or for NULL @p current.
 * @warning Registry mutation during traversal is not synchronized.
 */
nxt_object_header_t *nxt_object_get_next(
    const nxt_object_header_t *current,
    nxt_object_type_t type);

#ifdef __cplusplus
}
#endif

#endif

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
