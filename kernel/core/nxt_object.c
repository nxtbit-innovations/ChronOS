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
 * storage. ID wraparound and reuse are not handled.
 *
 * @warning
 * The ID counter and registry are unsynchronized. Callers must prevent
 * concurrent initialization, registration, removal, lookup, and traversal.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_object.h"
#include "nxt_scheduler.h"
#include "nxt_list.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ============================================================================
 * INTERNAL OBJECT ID COUNTER
 * ============================================================================
 * NOTE:
 * For SMP future → replace with atomic or critical section protected counter
 */
/** @brief Next object ID; incremented without overflow or concurrency checks. */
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

/* Populate metadata without registering or initializing the intrusive node. */
nxt_kernel_status_t nxt_object_init(
    nxt_object_header_t *object,
    nxt_object_type_t type,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags)
{
    if (!object)
        return NXT_KERNEL_NULL_PTR;

    object->magic = NXT_OBJECT_MAGIC;
    object->type  = (uint16_t)type;
    object->flags = flags;

    object->id = nxt_object_id_counter++;

    object->owner = NULL;
    object->privilege   = privilege;
    object->permissions = permission;

    memset(object->name, 0, sizeof(object->name));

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
    if (object == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t status =
        nxt_object_is_valid(
            object,
            (nxt_object_type_t)object->type
        );

    if (status != NXT_KERNEL_OK) {
        return status;
    }

    nxt_list_push_back(
        &g_object_list,
        &object->registry_node
    );

    return NXT_KERNEL_OK;
}

/* ============================================================================
 * UNREGISTER OBJECT
 * ============================================================================
 */
/* Remove the embedded node without checking membership or header validity. */
nxt_kernel_status_t nxt_object_unregister(
    nxt_object_header_t *object)
{
    if (object == NULL)
    {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_list_remove(
        &g_object_list,
        &object->registry_node
    );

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
    for (const nxt_list_node_t *node = g_object_list.head;
         node != NULL;
         node = node->next) {
        if (node == &object->registry_node) {
            return true;
        }
    }

    return false;
}

/* Perform a linear registry scan for the first matching ID. */
nxt_object_header_t *nxt_object_find(uint32_t id)
{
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
            return object;
        }
    }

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
    if (object == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t st =
        nxt_object_is_valid(
            object,
            (nxt_object_type_t)object->type
        );

    if (st != NXT_KERNEL_OK) {
        return st;
    }

    /* Remove from global object registry. */
    st = nxt_object_unregister(object);
    if (st != NXT_KERNEL_OK) {
        return st;
    }

    object->flags |= NXT_OBJECT_FLAG_DELETED;

    /* Poison magic to detect use-after-free. */
    object->magic = 0U;

    object->owner       = NULL;
    object->permissions = 0U;
    object->type        = NXT_OBJECT_NONE;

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
    if (!object || !id_out)
        return NXT_KERNEL_NULL_PTR;

    nxt_kernel_status_t st = nxt_object_is_valid(object, object->type);
    if (st != NXT_KERNEL_OK)
        return st;

    *id_out = object->id;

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
    if (object == NULL)
        return NXT_KERNEL_NULL_PTR;

    object->owner = owner;
    object->flags &= (uint16_t)~NXT_OBJECT_FLAG_SHARED;
    return NXT_KERNEL_OK;
}

/* Explicitly make an object accessible to every non-kernel task. */
nxt_kernel_status_t nxt_object_set_shared(nxt_object_header_t *object)
{
    if (object == NULL)
        return NXT_KERNEL_NULL_PTR;

    object->flags |= NXT_OBJECT_FLAG_SHARED;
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
            return object;
        }
    }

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
    if (current == NULL) {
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
            return object;
        }

        node = node->next;
    }

    return NULL;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
