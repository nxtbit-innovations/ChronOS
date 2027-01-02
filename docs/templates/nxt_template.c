/**
 * ============================================================================
 * @file    nxt_module_name.c
 * @brief   NxtCore-SRT <Module Name> Implementation
 * ============================================================================
 *
 * @details
 *
 * This file implements the <Module Name> subsystem.
 *
 *
 * Responsibilities:
 *
 *      - Module implementation
 *      - Internal state management
 *      - Private helper functions
 *
 *
 * This module does NOT:
 *
 *      - Handle architecture specific operations
 *      - Access hardware directly
 *
 *
 * Hardware specific implementation:
 *
 *      nxt_port_xxx.c
 *
 *
 * ============================================================================
 */

/*
 * ============================================================================
 * Includes
 * ============================================================================
 */

#include "nxt_module_name.h"
#include "chronos_config.h"
#include "nxt_debug.h"
#include "nxt_assert.h"

#include <stddef.h>
#include <string.h>

/*
 * ============================================================================
 * Build Configuration Checks
 * ============================================================================
 */

#if !NXT_CONFIG_MODULE_NAME_ENABLE
#error "Nxt module disabled"
#endif


/*
 * ============================================================================
 * Private Macros
 * ============================================================================
 */
/**
 * Internal magic value.
 *
 * Used for corruption detection.
 */
#define NXT_MODULE_NAME_MAGIC     0x4E58544D


/**
 * Internal validation macro.
 */
#define NXT_MODULE_NAME_VALID(x)  \
        ((x)->magic == NXT_MODULE_NAME_MAGIC)


/*
 * ============================================================================
 * Private Types
 * ============================================================================
 */
/**
 * @brief Internal module object.
 *
 * Not visible outside this file.
 */
typedef struct
{

    uint32_t magic;


    nxt_module_name_state_t state;


    uint32_t flags;


} nxt_module_name_control_t;


/*
 * ============================================================================
 * Private Global Variables
 * ============================================================================
 */
/**
 * Module control object.
 *
 * Single instance.
 *
 */
static nxt_module_name_control_t
g_module_name;


/*
 * ============================================================================
 * Private Function Prototypes
 * ============================================================================
 */
/**
 * @brief Validate module object.
 *
 */
static bool
nxt_module_name_validate(void);


/**
 * @brief Internal reset.
 *
 */
static void
nxt_module_name_reset(void);


/*
 * ============================================================================
 * Public Functions
 * ============================================================================
 */


nxt_status_t
nxt_module_name_init(
        const nxt_module_name_config_t *config
)
{

    memset( &g_module_name, 0, sizeof(g_module_name) );


    g_module_name.magic = NXT_MODULE_NAME_MAGIC;

    g_module_name.state = NXT_MODULE_NAME_INITIALIZED;

    return NXT_OK;

}


nxt_status_t
nxt_module_name_start(void)
{

    if(!nxt_module_name_validate()) {
        return NXT_ERROR;
    }

    g_module_name.state = NXT_MODULE_NAME_RUNNING;

    return NXT_OK;
}


nxt_module_name_state_t
nxt_module_name_get_state(void)
{
    return g_module_name.state;
}


/*
 * ============================================================================
 * Private Functions
 * ============================================================================
 */

static bool
nxt_module_name_validate(void)
{
    return (g_module_name.magic == NXT_MODULE_NAME_MAGIC);
}


static void
nxt_module_name_reset(void)
{

    memset( &g_module_name, 0,sizeof(g_module_name));
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
