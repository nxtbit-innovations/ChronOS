/******************************************************************************
 * @file    test_security.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 1.0.0
 *
 * @brief   Security and syscall validation regression tests.
 *
 * @details
 * These tests cover the kernel’s primary defensive checks:
 *  - null request rejection
 *  - malformed magic/version/size
 *  - unsupported syscall IDs
 *  - object ownership enforcement semantics
 *
 * @note
 * The validation cases use the registered delay-syscall entry as the expected
 * request schema.
 *
 * @warning
 * These tests validate return statuses only; they do not invoke a syscall.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_test.h"
#include "nxt_syscall_priv.h"
#include "nxt_object.h"
#include "nxt_stack.h"
#include <string.h>

/** @brief Verifies rejection of a null syscall request pointer. */
static void security_test_null_request(void)
{
    const nxt_syscall_entry_t *entry = nxt_syscall_get_entry(NXT_SYSCALL_DELAY);

    NXT_TEST_ASSERT(entry != NULL);
    NXT_TEST_ASSERT(nxt_syscall_validate(NULL, entry, 0U) == NXT_KERNEL_NULL_PTR);
}

/** @brief Verifies rejection of a request with an invalid magic value. */
static void security_test_bad_magic(void)
{
    nxt_syscall_req_t req;
    const nxt_syscall_entry_t *entry = nxt_syscall_get_entry(NXT_SYSCALL_DELAY);

    memset(&req, 0, sizeof(req));
    req.id = NXT_SYSCALL_DELAY;
    req.version = NXT_SYSCALL_VERSION;
    req.size = sizeof(req);
    req.magic = 0U;

    NXT_TEST_ASSERT(entry != NULL);
    NXT_TEST_ASSERT(nxt_syscall_validate(&req, entry, 0U) == NXT_KERNEL_BAD_MAGIC);
}

/** @brief Verifies rejection of an unsupported syscall request version. */
static void security_test_bad_version(void)
{
    nxt_syscall_req_t req;
    const nxt_syscall_entry_t *entry = nxt_syscall_get_entry(NXT_SYSCALL_DELAY);

    memset(&req, 0, sizeof(req));
    req.id = NXT_SYSCALL_DELAY;
    req.version = (uint16_t)(NXT_SYSCALL_VERSION + 1U);
    req.size = sizeof(req);
    req.magic = NXT_SYSCALL_MAGIC;

    NXT_TEST_ASSERT(entry != NULL);
    NXT_TEST_ASSERT(nxt_syscall_validate(&req, entry, 0U) == NXT_KERNEL_BAD_VERSION);
}

/** @brief Verifies rejection of a request smaller than the expected schema. */
static void security_test_bad_size(void)
{
    nxt_syscall_req_t req;
    const nxt_syscall_entry_t *entry = nxt_syscall_get_entry(NXT_SYSCALL_DELAY);

    memset(&req, 0, sizeof(req));
    req.id = NXT_SYSCALL_DELAY;
    req.version = NXT_SYSCALL_VERSION;
    req.size = sizeof(req) - 1U;
    req.magic = NXT_SYSCALL_MAGIC;

    NXT_TEST_ASSERT(entry != NULL);
    NXT_TEST_ASSERT(nxt_syscall_validate(&req, entry, 0U) == NXT_KERNEL_INVALID_SIZE);
}

/** @brief Verifies rejection of an out-of-range syscall identifier. */
static void security_test_invalid_id(void)
{
    nxt_syscall_req_t req;
    const nxt_syscall_entry_t *entry = nxt_syscall_get_entry(NXT_SYSCALL_DELAY);

    memset(&req, 0, sizeof(req));
    req.id = NXT_SYSCALL_MAX;
    req.version = NXT_SYSCALL_VERSION;
    req.size = sizeof(req);
    req.magic = NXT_SYSCALL_MAGIC;

    NXT_TEST_ASSERT(entry != NULL);
    NXT_TEST_ASSERT(nxt_syscall_validate(&req, entry, 0U) == NXT_KERNEL_UNSUPPORTED_SYSCALL);
}

/** @brief Verifies exact owner-pointer matching for a static mutex object. */
static void security_test_object_owner(void)
{
    nxt_object_header_t obj;
    uint32_t owner_a = 0xA5A5A5A5U;
    uint32_t owner_b = 0x5A5A5A5AU;

    memset(&obj, 0, sizeof(obj));

    NXT_TEST_ASSERT(nxt_object_init(&obj,
                                   NXT_OBJECT_MUTEX,
                                   NXT_PRIV_USER,
                                   NXT_PERM_MUTEX_LOCK,
                                   NXT_OBJECT_FLAG_STATIC) == NXT_KERNEL_OK);

    NXT_TEST_ASSERT(nxt_object_is_owned_by(&obj, &owner_a) == false);
    NXT_TEST_ASSERT(nxt_object_set_owner(&obj, &owner_a) == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(nxt_object_is_owned_by(&obj, &owner_a) == true);
    NXT_TEST_ASSERT(nxt_object_is_owned_by(&obj, &owner_b) == false);
    NXT_TEST_ASSERT(nxt_object_is_owned_by(&obj, NULL) == false);
    NXT_TEST_ASSERT(nxt_object_set_shared(&obj) == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(nxt_object_is_owned_by(&obj, &owner_b) == true);
}

/** @brief Verifies timer callbacks cannot be registered by user tasks. */
static void security_test_timer_create_is_kernel_only(void)
{
    const nxt_syscall_entry_t *entry =
        nxt_syscall_get_entry(NXT_SYSCALL_TIMER_CREATE);

    NXT_TEST_ASSERT(entry != NULL);
    NXT_TEST_ASSERT(entry->privilege == NXT_PRIV_KERNEL);
}

/** @brief Verifies event-flags deletion has its own capability bit. */
static void security_test_event_flags_delete_permission(void)
{
    const nxt_syscall_entry_t *entry =
        nxt_syscall_get_entry(NXT_SYSCALL_EVENT_FLAGS_DESTROY);

    NXT_TEST_ASSERT(entry != NULL);
    NXT_TEST_ASSERT(entry->permissions == NXT_PERM_EVENT_FLAGS_DESTROY);
}

/** @brief Verifies stack overflow checks detect a damaged bottom canary. */
static void security_test_stack_guard(void)
{
    uint32_t stack[32];
    nxt_tcb_t tcb;

    memset(&tcb, 0, sizeof(tcb));
    tcb.stack_base = stack;
    tcb.stack_size = sizeof(stack) / sizeof(stack[0]);
    tcb.sp = &stack[31];
    nxt_stack_init_pattern(stack, tcb.stack_size);

    NXT_TEST_ASSERT(nxt_stack_check_overflow(&tcb) == NXT_KERNEL_OK);
    stack[0] = 0U;
    NXT_TEST_ASSERT(
        nxt_stack_check_overflow(&tcb) == NXT_KERNEL_TASK_STACK_OVERFLOW);
}

/** @brief Performs no cleanup because each case uses only local objects. */
static void security_teardown(void)
{
}

/** @brief Test descriptor for null-request validation. */
NXT_TEST_DEFINE(test_security_null_request)
=
{
    .id       = NXT_TEST_SECURITY_NULL_REQUEST,
    .name     = "security_null_request",
    .setup    = NULL,
    .run      = security_test_null_request,
    .teardown = security_teardown,
};

/** @brief Test descriptor for request-magic validation. */
NXT_TEST_DEFINE(test_security_bad_magic)
=
{
    .id       = NXT_TEST_SECURITY_BAD_MAGIC,
    .name     = "security_bad_magic",
    .setup    = NULL,
    .run      = security_test_bad_magic,
    .teardown = security_teardown,
};

/** @brief Test descriptor for request-version validation. */
NXT_TEST_DEFINE(test_security_bad_version)
=
{
    .id       = NXT_TEST_SECURITY_BAD_VERSION,
    .name     = "security_bad_version",
    .setup    = NULL,
    .run      = security_test_bad_version,
    .teardown = security_teardown,
};

/** @brief Test descriptor for request-size validation. */
NXT_TEST_DEFINE(test_security_bad_size)
=
{
    .id       = NXT_TEST_SECURITY_BAD_SIZE,
    .name     = "security_bad_size",
    .setup    = NULL,
    .run      = security_test_bad_size,
    .teardown = security_teardown,
};

/** @brief Test descriptor for syscall-identifier validation. */
NXT_TEST_DEFINE(test_security_invalid_id)
=
{
    .id       = NXT_TEST_SECURITY_INVALID_ID,
    .name     = "security_invalid_id",
    .setup    = NULL,
    .run      = security_test_invalid_id,
    .teardown = security_teardown,
};

/** @brief Test descriptor for object ownership checks. */
NXT_TEST_DEFINE(test_security_object_owner)
=
{
    .id       = NXT_TEST_SECURITY_OBJECT_OWNER,
    .name     = "security_object_owner",
    .setup    = NULL,
    .run      = security_test_object_owner,
    .teardown = security_teardown,
};

/** @brief Test descriptor for timer callback privilege policy. */
NXT_TEST_DEFINE(test_security_timer_create_privilege)
=
{
    .id       = NXT_TEST_SECURITY_TIMER_CREATE_PRIVILEGE,
    .name     = "security_timer_create_privilege",
    .setup    = NULL,
    .run      = security_test_timer_create_is_kernel_only,
    .teardown = security_teardown,
};

/** @brief Test descriptor for event-flags delete capability routing. */
NXT_TEST_DEFINE(test_security_event_flags_delete_permission)
=
{
    .id       = NXT_TEST_SECURITY_EVENT_FLAGS_DELETE_PERMISSION,
    .name     = "security_event_flags_delete_permission",
    .setup    = NULL,
    .run      = security_test_event_flags_delete_permission,
    .teardown = security_teardown,
};

/** @brief Test descriptor for stack-canary detection. */
NXT_TEST_DEFINE(test_security_stack_guard)
=
{
    .id       = NXT_TEST_SECURITY_STACK_GUARD,
    .name     = "security_stack_guard",
    .setup    = NULL,
    .run      = security_test_stack_guard,
    .teardown = security_teardown,
};

/** @brief Registers all security test descriptors with the test framework. */
void nxt_test_security_register(void)
{
    NXT_REGISTER_TEST(test_security_null_request);
    NXT_REGISTER_TEST(test_security_bad_magic);
    NXT_REGISTER_TEST(test_security_bad_version);
    NXT_REGISTER_TEST(test_security_bad_size);
    NXT_REGISTER_TEST(test_security_invalid_id);
    NXT_REGISTER_TEST(test_security_object_owner);
    NXT_REGISTER_TEST(test_security_timer_create_privilege);
    NXT_REGISTER_TEST(test_security_event_flags_delete_permission);
    NXT_REGISTER_TEST(test_security_stack_guard);
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
