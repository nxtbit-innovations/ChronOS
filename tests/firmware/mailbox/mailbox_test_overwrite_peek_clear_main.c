/******************************************************************************
 * @file    mailbox_test_overwrite_peek_clear_main.c
 * @author  NxtCore-SRT
 * @brief   Exercise mailbox overwrite, peek and clear on target.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "../test_common.h"

#include "nxt_mailbox.h"
#include "nxt_task.h"

#define STACK_SIZE_WORDS 512U
#define TEST_SUITE_ID 0x1105U

static nxt_tcb_t test_tcb;
static uint32_t test_stack[STACK_SIZE_WORDS];
static nxt_mailbox_t test_mailbox;
static uint32_t mailbox_storage;

static void mailbox_test_task(void *arg)
{
    uint32_t results = 0U;
    uint32_t value = UINT32_MAX;
    nxt_mailbox_stats_t stats;
    nxt_mailbox_state_t state = NXT_MAILBOX_EMPTY;

    (void)arg;
    NXT_TEST_ASSERT(
        nxt_mailbox_create(
            &test_mailbox, &mailbox_storage, sizeof(mailbox_storage)) ==
            NXT_KERNEL_OK &&
            nxt_mailbox_get_state(&test_mailbox, &state) == NXT_KERNEL_OK &&
            state == NXT_MAILBOX_EMPTY,
        TEST_SUITE_ID, 1U << 0, results);

    NXT_TEST_ASSERT(
        nxt_mailbox_receive(&test_mailbox, &value, NXT_NO_WAIT) ==
            NXT_KERNEL_TIMEOUT &&
            nxt_mailbox_send(&test_mailbox, &(uint32_t){11U}, NXT_NO_WAIT) ==
            NXT_KERNEL_OK &&
            nxt_mailbox_peek(&test_mailbox, &value) == NXT_KERNEL_OK &&
            value == 11U,
        TEST_SUITE_ID, 1U << 1, results);

    value = 22U;
    NXT_TEST_ASSERT(
        nxt_mailbox_send(&test_mailbox, &value, NXT_NO_WAIT) == NXT_KERNEL_OK &&
            nxt_mailbox_receive(&test_mailbox, &value, NXT_NO_WAIT) ==
                NXT_KERNEL_OK &&
            value == 22U &&
            nxt_mailbox_get_state(&test_mailbox, &state) == NXT_KERNEL_OK &&
            state == NXT_MAILBOX_EMPTY,
        TEST_SUITE_ID, 1U << 2, results);

    NXT_TEST_ASSERT(
        nxt_mailbox_get_stats(&test_mailbox, &stats) == NXT_KERNEL_OK && stats.send_count == 2U &&
            stats.receive_count == 1U && stats.overwrite_count == 1U &&
            stats.receive_fail == 1U,
        TEST_SUITE_ID, 1U << 3, results);

    NXT_TEST_ASSERT(
        nxt_mailbox_send(&test_mailbox, &value, NXT_NO_WAIT) == NXT_KERNEL_OK &&
            nxt_mailbox_clear(&test_mailbox) == NXT_KERNEL_OK &&
            nxt_mailbox_get_state(&test_mailbox, &state) == NXT_KERNEL_OK &&
            state == NXT_MAILBOX_EMPTY &&
            mailbox_storage == 0U,
        TEST_SUITE_ID, 1U << 4, results);

    NXT_TEST_FINISH(TEST_SUITE_ID, results);
    for (;;) {
        (void)nxt_delay(100U);
    }
}

int main(void)
{
    nxt_test_init();
    if (nxt_task_create(
            &test_tcb, mailbox_test_task, NULL,
            (uint8_t *)"MailboxTest", test_stack,
            STACK_SIZE_WORDS, 2U) != NXT_TEST_API_OK) {
        for (;;) {
        }
    }
    nxt_os_start();
    for (;;) {
    }
}
