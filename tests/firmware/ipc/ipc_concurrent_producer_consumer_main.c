/******************************************************************************
 * @file    ipc_concurrent_producer_consumer_main.c
 * @author  NxtCore-SRT
 * @brief   Exercise concurrent queue producer and consumer tasks on target.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "../test_common.h"

#include "nxt_queue.h"
#include "nxt_task.h"

#define STACK_SIZE_WORDS 384U
#define TEST_SUITE_ID 0x1110U
#define ITEM_COUNT 128U

static nxt_queue_t test_queue;
static uint32_t queue_storage[4];
static nxt_tcb_t producer_tcb;
static nxt_tcb_t consumer_tcb;
static uint32_t producer_stack[STACK_SIZE_WORDS];
static uint32_t consumer_stack[STACK_SIZE_WORDS];
static volatile uint32_t produced;
static volatile uint32_t consumed;
static volatile uint32_t failure;

static void producer_task(void *argument)
{
    (void)argument;
    for (uint32_t value = 0U; value < ITEM_COUNT; ++value) {
        nxt_api_status_t status;
        do {
            status = nxt_queue_send(&test_queue, &value, NXT_NO_WAIT);
            if (status == NXT_KERNEL_QUEUE_FULL) {
                (void)nxt_yield();
            }
        } while (status == NXT_KERNEL_QUEUE_FULL);
        if (status != NXT_KERNEL_OK) {
            failure = 1U;
            break;
        }
        produced++;
        (void)nxt_yield();
    }
    for (;;) {
        (void)nxt_delay(100U);
    }
}

static void consumer_task(void *argument)
{
    uint32_t results = 0U;
    (void)argument;
    while (consumed < ITEM_COUNT && failure == 0U) {
        uint32_t value = UINT32_MAX;
        nxt_api_status_t status = nxt_queue_receive(
            &test_queue, &value, NXT_NO_WAIT);
        if (status == NXT_KERNEL_QUEUE_EMPTY) {
            (void)nxt_yield();
            continue;
        }
        if (status != NXT_KERNEL_OK || value != consumed) {
            failure = 1U;
            break;
        }
        consumed++;
        (void)nxt_yield();
    }
    while (produced < ITEM_COUNT && failure == 0U) {
        (void)nxt_yield();
    }
    NXT_TEST_ASSERT(failure == 0U && produced == ITEM_COUNT &&
        consumed == ITEM_COUNT, TEST_SUITE_ID, 1U, results);
    NXT_TEST_FINISH(TEST_SUITE_ID, results);
    for (;;) {
        (void)nxt_delay(100U);
    }
}

int main(void)
{
    nxt_test_init();
    if (nxt_queue_create(&test_queue, queue_storage, sizeof(uint32_t),
            4U) != NXT_KERNEL_OK ||
        nxt_object_set_shared(&test_queue.obj_header) != NXT_KERNEL_OK ||
        nxt_task_create(&producer_tcb, producer_task, NULL,
            (uint8_t *)"IPCProducer", producer_stack, STACK_SIZE_WORDS,
            2U) != NXT_TEST_API_OK ||
        nxt_task_create(&consumer_tcb, consumer_task, NULL,
            (uint8_t *)"IPCConsumer", consumer_stack, STACK_SIZE_WORDS,
            2U) != NXT_TEST_API_OK) {
        for (;;) {
        }
    }
    nxt_os_start();
    for (;;) {
    }
}
