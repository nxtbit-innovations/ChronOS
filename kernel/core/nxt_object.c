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
static uint32_t nxt_object_id_counter = 1;

/* ============================================================================
 * GLOBAL OBJECT REGISTRY
 * ============================================================================
 *
 * Contains every currently registered kernel object.
 *
 * The list stores object headers through their embedded registry_node.
 */
static nxt_list_t g_object_list;

/* ============================================================================
 * OBJECT SYSTEM INITIALIZATION
 * ============================================================================
 */

void nxt_object_system_init(void)
{
    nxt_list_init(&g_object_list);

    nxt_object_id_counter = 1U;
}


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

    memset(object->name, 0, sizeof(object->name));

    return NXT_KERNEL_OK;
}

/* ============================================================================
 * REGISTER OBJECT
 * ============================================================================
 */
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
nxt_kernel_status_t nxt_object_set_owner(
    nxt_object_header_t *object,
    void *owner)
{
    if (object == NULL)
        return NXT_KERNEL_NULL_PTR;

    object->owner = owner;
    return NXT_KERNEL_OK;
}

/* ============================================================================
 * IS OWNED BY
 * ============================================================================
 */
bool nxt_object_is_owned_by(
    const nxt_object_header_t *object,
    const void *owner)
{
    if (object == NULL)
        return false;

    if (object->owner == NULL)
        return true;

    if (owner == NULL)
        return false;

    return object->owner == owner;
}

/* ============================================================================
 * GET FIRST OBJECT
 * ============================================================================
 */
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