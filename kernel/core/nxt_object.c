/******************************************************************************
 * @file    nxt_object.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Implements kernel object metadata and the global registry.
 *
 * @details
 * Assigns monotonically increasing IDs, validates object headers, manages
 * object names and owner identities, and links caller-owned headers into a
 * single type-filterable registry list.
 *
 * @note
 * Destruction invalidates metadata but does not release the containing object
 * storage. ID exhaustion rejects new initialization rather than reusing IDs.
 *
 * @warning
 * Registry operations serialize with kernel critical sections. Callers must
 * hold serialization across multi-call traversal and the lifetime of returned pointers.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_object.h"
#include "nxt_scheduler.h"
#include "nxt_kernel.h"
#include "nxt_list.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ============================================================================
 * INTERNAL OBJECT ID COUNTER
 * ============================================================================
 * NOTE:
 * For SMP future â†’ replace with atomic or critical section protected counter
 */
/** @brief Next object ID; serialized allocation stops when the counter wraps. */
static uint32_t nxt_object_id_counter = 1;

/* ============================================================================
 * GLOBAL OBJECT REGISTRY
 * ============================================================================
 *
 * Contains every currently registered kernel object.
 *
 * The list stores object headers through their embedded registry_node.
 */
/** @brief Global intrusive list containing all registered object headers. */
static nxt_list_t g_object_list;

/* ============================================================================
 * OBJECT SYSTEM INITIALIZATION
 * ============================================================================
 */

/* Reset registry linkage and restart ID assignment from one. */
void nxt_object_system_init(void)
{
    nxt_list_init(&g_object_list);

    nxt_object_id_counter = 1U;
}


/* ============================================================================
 * INIT OBJECT
 * ============================================================================
 */

/* Initialize metadata and detached linkage; reject registered storage. */
nxt_kernel_status_t nxt_object_init(
    nxt_object_header_t *object,
    nxt_object_type_t type,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags)
{
    if (!object)
        return NXT_KERNEL_NULL_PTR;

    uint32_t irq_state = nxt_kernel_enter_critical();
    if (nxt_object_is_registered(object)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BUSY;
    }
    if (type <= NXT_OBJECT_NONE || type > NXT_OBJECT_DEVICE ||
        privilege > NXT_PRIV_KERNEL || (flags & NXT_OBJECT_FLAG_DELETED) != 0U ||
        nxt_object_id_counter == 0U) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_INVALID_PARAM;
    }
    memset(&object->registry_node, 0, sizeof(object->registry_node));
    object->magic = NXT_OBJECT_MAGIC;
    object->type  = (uint16_t)type;
    object->flags = flags;

    object->id = nxt_object_id_counter++;

    object->owner = NULL;
    object->privilege   = privilege;
    object->permissions = permission;

    memset(object->name, 0, sizeof(object->name));

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/* ============================================================================
 * REGISTER OBJECT
 * ============================================================================
 */
/* Validate the header and append its embedded node to the global list. */
nxt_kernel_status_t nxt_object_register(
    nxt_object_header_t *object)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (object == NULL) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t status =
        nxt_object_is_valid(
            object,
            (nxt_object_type_t)object->type
        );

    if (status != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    if (object->registry_node.owner != NULL) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BUSY;
    }
    nxt_list_push_back(
        &g_object_list,
        &object->registry_node
    );

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/* ============================================================================
 * UNREGISTER OBJECT
 * ============================================================================
 */
/* Unlink only a node currently owned by the central registry. */
nxt_kernel_status_t nxt_object_unregister(
    nxt_object_header_t *object)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (object == NULL)
    {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    if (object->registry_node.owner != &g_object_list) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BAD_OBJECT;
    }

    nxt_list_remove(
        &g_object_list,
        &object->registry_node
    );

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/* ============================================================================
 * SET OBJECT NAME
 * ============================================================================
 */
/* Copy at most capacity minus one bytes and force null termination. */
nxt_kernel_status_t nxt_object_set_name(
    nxt_object_header_t *object,
    const char *name)
{
    if ((object == NULL) || (name == NULL))
    {
        return NXT_KERNEL_NULL_PTR;
    }

    strncpy(object->name,
            name,
            NXT_OBJECT_NAME_MAX_LEN - 1U);

    object->name[NXT_OBJECT_NAME_MAX_LEN - 1U] = '\0';

    return NXT_KERNEL_OK;
}

/* ============================================================================
 * FIND OBJECT
 * ============================================================================
 */
/* Compare node addresses without reading a potentially uninitialized header. */
bool nxt_object_is_registered(const nxt_object_header_t *object)
{
    if (object == NULL) {
        return false;
    }
    uint32_t irq_state = nxt_kernel_enter_critical();
    for (const nxt_list_node_t *node = g_object_list.head;
         node != NULL; node = node->next) {
        if (node == &object->registry_node) {
            nxt_kernel_exit_critical(irq_state);
            return true;
        }
    }
    nxt_kernel_exit_critical(irq_state);
    return false;
}

/* Perform a linear registry scan for the first matching ID. */
nxt_object_header_t *nxt_object_find(uint32_t id)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    nxt_list_node_t *node;

    for (node = g_object_list.head;
         node != NULL;
         node = node->next) {
        nxt_object_header_t *object =
            NXT_CONTAINER_OF(
                node,
                nxt_object_header_t,
                registry_node
            );

        if (object->id == id)
        {
            nxt_kernel_exit_critical(irq_state);
            return object;
        }
    }

    nxt_kernel_exit_critical(irq_state);
    return NULL;
}

/* ============================================================================
 * VALIDATE OBJECT
 * ============================================================================
 */

/* Check magic and lifecycle before enforcing an exact type match. */
nxt_kernel_status_t nxt_object_is_valid(
    const nxt_object_header_t *object,
          nxt_object_type_t type
    )
{
    if (!object)
        return NXT_KERNEL_NULL_PTR;

    if (object->magic != NXT_OBJECT_MAGIC)
        return NXT_KERNEL_BAD_MAGIC;

    if (object->type == NXT_OBJECT_NONE)
        return NXT_KERNEL_INVALID_OBJECT;

    if (object->flags & NXT_OBJECT_FLAG_DELETED)
        return NXT_KERNEL_UNSUPPORTED_OP;

    if (object->type != type)
        return NXT_KERNEL_INVALID_TYPE;

    return NXT_KERNEL_OK;
}

/* ============================================================================
 * DESTROY OBJECT
 * ============================================================================
 */

/* Unlink the object, retain the deleted flag, and poison identifying fields. */
nxt_kernel_status_t nxt_object_destroy(
    nxt_object_header_t *object)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (object == NULL) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t st =
        nxt_object_is_valid(
            object,
            (nxt_object_type_t)object->type
        );

    if (st != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return st;
    }

    /* Remove from global object registry. */
    st = nxt_object_unregister(object);
    if (st != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return st;
    }

    object->flags |= NXT_OBJECT_FLAG_DELETED;

    /* Poison magic to detect use-after-free. */
    object->magic = 0U;

    object->owner       = NULL;
    object->permissions = 0U;
    object->type        = NXT_OBJECT_NONE;

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/* ============================================================================
 * GET ID
 * ============================================================================
 */

/* Validate against the object's own stored type before returning its ID. */
nxt_kernel_status_t nxt_object_get_id(
    const nxt_object_header_t *object,
    uint32_t *id_out)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (!object || !id_out) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t st = nxt_object_is_valid(object, object->type);
    if (st != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return st;
    }

    *id_out = object->id;

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/* ============================================================================
 * SET OWNER
 * ============================================================================
 */
/* Store owner identity directly; NULL reserves the object for kernel use. */
nxt_kernel_status_t nxt_object_set_owner(
    nxt_object_header_t *object,
    void *owner)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (object == NULL) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    object->owner = owner;
    object->flags &= (uint16_t)~NXT_OBJECT_FLAG_SHARED;
    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/* Explicitly make an object accessible to every non-kernel task. */
nxt_kernel_status_t nxt_object_set_shared(nxt_object_header_t *object)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (object == NULL) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    object->flags |= NXT_OBJECT_FLAG_SHARED;
    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/* ============================================================================
 * IS OWNED BY
 * ============================================================================
 */
/* Require an exact owner match or an explicit shared-access grant. */
bool nxt_object_is_owned_by(
    const nxt_object_header_t *object,
    const void *owner)
{
    if (object == NULL || owner == NULL)
        return false;

    return (object->flags & NXT_OBJECT_FLAG_SHARED) != 0U ||
           (object->owner != NULL && object->owner == owner);
}

/* ============================================================================
 * GET FIRST OBJECT
 * ============================================================================
 */
/* Start a linear type-filtered traversal at the registry head. */
nxt_object_header_t *nxt_object_get_first(
    nxt_object_type_t type)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    nxt_list_node_t *node;

    for (node = g_object_list.head;
         node != NULL;
         node = node->next) {
        nxt_object_header_t *object =
            NXT_CONTAINER_OF(
                node,
                nxt_object_header_t,
                registry_node
            );

        if (object->type == (uint16_t)type){
            nxt_kernel_exit_critical(irq_state);
            return object;
        }
    }

    nxt_kernel_exit_critical(irq_state);
    return NULL;
}


/* ============================================================================
 * GET NEXT OBJECT
 * ============================================================================
 */

/* Continue a linear type-filtered traversal after the current node. */
nxt_object_header_t *nxt_object_get_next(
    const nxt_object_header_t *current,
    nxt_object_type_t type)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (current == NULL) {
        nxt_kernel_exit_critical(irq_state);
        return NULL;
    }

    nxt_list_node_t *node = current->registry_node.next;

    while (node != NULL)
    {
        nxt_object_header_t *object =
            NXT_CONTAINER_OF(
                node,
                nxt_object_header_t,
                registry_node
            );

        if (object->type == (uint16_t)type) {
            nxt_kernel_exit_critical(irq_state);
            return object;
        }

        node = node->next;
    }

    nxt_kernel_exit_critical(irq_state);
    return NULL;
}


/*==============================================================================
 *                           REVOKE OBJECT OWNERSHIP
 *============================================================================*/

/**
 * @brief Remove ownership grants belonging to a terminated task lifetime.
 * @param[in] owner Task identity whose grants must be revoked.
 * @note Reusing the TCB address does not restore these grants.
 */
void nxt_object_revoke_owner(const void *owner)
{
    if (owner == NULL) {
        return;
    }
    uint32_t irq_state = nxt_kernel_enter_critical();
    for (nxt_list_node_t *node = g_object_list.head; node != NULL; node = node->next) {
        nxt_object_header_t *object = NXT_CONTAINER_OF(node, nxt_object_header_t, registry_node);
        if (object->owner == owner) {
            object->owner = NULL;
        }
    }
    nxt_kernel_exit_critical(irq_state);
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
