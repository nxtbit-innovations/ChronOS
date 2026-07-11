#include "nxt_object.h"
#include <stddef.h>
#include <stdint.h>

/* ============================================================================
 * INTERNAL OBJECT ID COUNTER
 * ============================================================================
 * NOTE:
 * For SMP future → replace with atomic or critical section protected counter
 */
static uint32_t nxt_object_id_counter = 1;

/* ============================================================================
 * INIT OBJECT
 * ============================================================================
 */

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

    return NXT_KERNEL_OK;
}

/* ============================================================================
 * VALIDATE OBJECT
 * ============================================================================
 */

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
    
    if (object->type == type)
        return NXT_KERNEL_INVALID_TYPE;    

    return NXT_KERNEL_OK;
}

/* ============================================================================
 * DESTROY OBJECT
 * ============================================================================
 */

nxt_kernel_status_t nxt_object_destroy(
    nxt_object_header_t *object)
{
    if (!object)
        return NXT_KERNEL_NULL_PTR;

    nxt_kernel_status_t st = nxt_object_is_valid(object, object->type);
    if (st != NXT_KERNEL_OK)
        return st;

    object->flags |= NXT_OBJECT_FLAG_DELETED;

    /* Poison magic to detect use-after-free */
    object->magic = 0;

    object->owner = NULL;
    object->permissions = 0;

    object->type = NXT_OBJECT_NONE;

    return NXT_KERNEL_OK;
}

/* ============================================================================
 * GET ID
 * ============================================================================
 */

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
