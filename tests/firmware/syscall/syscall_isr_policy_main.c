/******************************************************************************
 * @file    syscall_isr_policy_main.c
 * @author  NxtCore-SRT
 * @brief   Verify direct ISR syscall admission and rejection on target.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "../test_common.h"

#include "nxt_queue.h"
#include "nxt_semaphore.h"
#include "nxt_event_flags.h"

#define TEST_SUITE_ID 0x1111U
#define STACK_SIZE_WORDS 256U

static nxt_queue_t isr_queue;
static nxt_semaphore_t isr_semaphore;
static nxt_event_flags_t isr_event;
static uint32_t queue_storage[2];
static uint32_t large_storage[17];
static uint32_t isr_queue_storage[2];
static nxt_queue_t large_queue;
static nxt_tcb_t isr_test_tcb;
static uint32_t isr_test_stack[STACK_SIZE_WORDS];
static volatile uint32_t test_status;
static uint32_t queue_value;
static volatile uint32_t irq_count;
static uint32_t test_results;

void EXTI0_IRQHandler(void)
{
    EXTI->PR = 1U;
    uint32_t value = ++irq_count;
    nxt_kernel_status_t give = nxt_semaphore_give(&isr_semaphore);
    nxt_kernel_status_t send = nxt_queue_send(&isr_queue, &value, NXT_NO_WAIT);
    nxt_kernel_status_t take = nxt_semaphore_take(&isr_semaphore, NXT_NO_WAIT);
    nxt_kernel_status_t block_take = nxt_semaphore_take(
        &isr_semaphore, NXT_WAIT_FOREVER);
    nxt_kernel_status_t large_send = nxt_queue_send(
        &large_queue, &value, NXT_NO_WAIT);
    nxt_kernel_status_t event_wait = nxt_event_flags_wait(
        &isr_event, 1U, NXT_EVENT_WAIT_ANY, NXT_NO_WAIT);
    if (give != NXT_KERNEL_OK || send != NXT_KERNEL_OK ||
        take != NXT_KERNEL_INVALID_CONTEXT ||
        block_take != NXT_KERNEL_INVALID_CONTEXT ||
        large_send != NXT_KERNEL_UNSUPPORTED_OP ||
        event_wait != NXT_KERNEL_INVALID_CONTEXT) {
        test_status = 1U;
    }
    __DSB();
}

static void trigger_irq(void)
{
    EXTI->PR = 1U;
    EXTI->SWIER |= 1U;
    __DSB();
    while (irq_count == 0U) {
    }
}

static void isr_test_task(void *argument)
{
    (void)argument;
    NVIC_EnableIRQ(EXTI0_IRQn);
    trigger_irq();
    NXT_TEST_ASSERT(nxt_queue_receive(&isr_queue, &queue_value, NXT_NO_WAIT) ==
            NXT_KERNEL_OK && queue_value == irq_count &&
        nxt_semaphore_take(&isr_semaphore, NXT_NO_WAIT) == NXT_KERNEL_OK &&
        test_status == 0U, TEST_SUITE_ID, 1U, test_results);
    NXT_TEST_FINISH(TEST_SUITE_ID, test_results);
    for (;;) {
        (void)nxt_delay(100U);
    }
}

int main(void)
{
    nxt_test_init();
    if (nxt_queue_create(&isr_queue, isr_queue_storage, sizeof(uint32_t), 2U) != NXT_KERNEL_OK ||
        nxt_queue_create(&large_queue, large_storage,
            sizeof(uint32_t), 17U) != NXT_KERNEL_OK ||
        nxt_semaphore_create(&isr_semaphore, 0U, 2U,
            NXT_PRIV_USER, NXT_PERM_NONE, NXT_OBJECT_FLAG_STATIC) != NXT_KERNEL_OK ||
        nxt_event_flags_create(&isr_event) != NXT_KERNEL_OK) {
        for (;;) {
        }
    }
    (void)nxt_object_set_shared(&isr_queue.obj_header);
    (void)nxt_object_set_shared(&isr_semaphore.object);
    (void)nxt_object_set_shared(&isr_event.obj_header);
    (void)nxt_object_set_shared(&large_queue.obj_header);

    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    SYSCFG->EXTICR[0] &= ~0xFUL;
    EXTI->FTSR &= ~1U;
    EXTI->RTSR |= 1U;
    EXTI->IMR |= 1U;
    NVIC_SetPriority(EXTI0_IRQn, 5U);
    NVIC_DisableIRQ(EXTI0_IRQn);
    if (nxt_task_create(&isr_test_tcb, isr_test_task, NULL,
            (uint8_t *)"ISRPolicy", isr_test_stack, STACK_SIZE_WORDS,
            1U) != NXT_TEST_API_OK) {
        for (;;) {
        }
    }
    nxt_os_start();
    for (;;) {
    }
}
