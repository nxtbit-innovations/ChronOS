/******************************************************************************
 * @file    panic_test_main.c
 * @brief   Trigger a controlled assertion or HardFault for debugger inspection.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "../test_common.h"

#include "nxt_panic.h"
#include "nxt_task.h"

#define PANIC_TASK_STACK_WORDS 256U

static nxt_tcb_t panic_task_tcb;
static uint32_t panic_task_stack[PANIC_TASK_STACK_WORDS];

/* Run from a task so the exception case captures a PSP frame. */
static void panic_test_task(void *arg)
{
    (void)arg;

#if defined(NXT_TEST_HARDFAULT)
    SCB->SHCSR &= ~SCB_SHCSR_USGFAULTENA_Msk;
    __DSB();
    __ISB();
    __asm volatile ("udf #0");
#else
    NXT_ASSERT(false);
#endif

    /* A debugger checks that the expected panic record was captured. */
    for (;;) {
    }
}

int main(void)
{
    nxt_test_init();

    if (nxt_task_create(
            &panic_task_tcb, panic_test_task, NULL,
            (uint8_t *)"PanicTest", panic_task_stack,
            PANIC_TASK_STACK_WORDS, 1U) == NXT_TEST_API_OK) {
        (void)nxt_os_start();
    }

    for (;;) {
    }
}
