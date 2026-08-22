/******************************************************************************
 * @file    test_security.c
 * @author  NxtCore-SRT
 *
 * @brief   Security and syscall validation regression tests.
 *
 * These tests cover the kernel’s primary defensive checks:
 *  - null request rejection
 *  - malformed magic/version/size
 *  - unsupported syscall IDs
 *  - object ownership enforcement semantics
 *
 ******************************************************************************/

#include "nxt_test.h"
#include "nxt_syscall_priv.h"
#include "nxt_object.h"
#include <string.h>

static void security_test_null_request(void)
{
    const nxt_syscall_entry_t *entry = nxt_syscall_get_entry(NXT_SYSCALL_DELAY);

    NXT_TEST_ASSERT(entry != NULL);
    NXT_TEST_ASSERT(nxt_syscall_validate(NULL, entry, 0U) == NXT_KERNEL_NULL_PTR);
}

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

    NXT_TEST_ASSERT(nxt_object_set_owner(&obj, &owner_a) == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(nxt_object_is_owned_by(&obj, &owner_a) == true);
    NXT_TEST_ASSERT(nxt_object_is_owned_by(&obj, &owner_b) == false);
}

static void security_teardown(void)
{
}

NXT_TEST_DEFINE(test_security_null_request)
=
{
    .id       = NXT_TEST_SECURITY_NULL_REQUEST,
    .name     = "security_null_request",
    .setup    = NULL,
    .run      = security_test_null_request,
    .teardown = security_teardown,
};

NXT_TEST_DEFINE(test_security_bad_magic)
=
{
    .id       = NXT_TEST_SECURITY_BAD_MAGIC,
    .name     = "security_bad_magic",
    .setup    = NULL,
    .run      = security_test_bad_magic,
    .teardown = security_teardown,
};

NXT_TEST_DEFINE(test_security_bad_version)
=
{
    .id       = NXT_TEST_SECURITY_BAD_VERSION,
    .name     = "security_bad_version",
    .setup    = NULL,
    .run      = security_test_bad_version,
    .teardown = security_teardown,
};

NXT_TEST_DEFINE(test_security_bad_size)
=
{
    .id       = NXT_TEST_SECURITY_BAD_SIZE,
    .name     = "security_bad_size",
    .setup    = NULL,
    .run      = security_test_bad_size,
    .teardown = security_teardown,
};

NXT_TEST_DEFINE(test_security_invalid_id)
=
{
    .id       = NXT_TEST_SECURITY_INVALID_ID,
    .name     = "security_invalid_id",
    .setup    = NULL,
    .run      = security_test_invalid_id,
    .teardown = security_teardown,
};

NXT_TEST_DEFINE(test_security_object_owner)
=
{
    .id       = NXT_TEST_SECURITY_OBJECT_OWNER,
    .name     = "security_object_owner",
    .setup    = NULL,
    .run      = security_test_object_owner,
    .teardown = security_teardown,
};

void nxt_test_security_register(void)
{
    NXT_REGISTER_TEST(test_security_null_request);
    NXT_REGISTER_TEST(test_security_bad_magic);
    NXT_REGISTER_TEST(test_security_bad_version);
    NXT_REGISTER_TEST(test_security_bad_size);
    NXT_REGISTER_TEST(test_security_invalid_id);
    NXT_REGISTER_TEST(test_security_object_owner);
}
