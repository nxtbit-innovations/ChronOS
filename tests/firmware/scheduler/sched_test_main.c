/**
 * @file    sched_test_main.c
 * @brief   NxtCore scheduler firmware test
 *
 * Test coverage:
 *   - Priority-based scheduling
 *   - Equal-priority task rotation
 *   - Task delay
 *   - Preemption
 *   - Idle task execution
 *   - Context-switch generation for NxTrace
 */

#include "stm32f401xe.h"

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_task.h"

#include <stdint.h>
#include <stdio.h>


/* ============================================================================
 * Configuration
 * ========================================================================== */

#define STACK_SIZE_WORDS       512U

#define HIGH_TASK_PRIORITY     3U
#define LOW_TASK_PRIORITY      1U

#define HIGH_TASK_DELAY_MS     100U
#define LOW_TASK_DELAY_MS      100U


/* ============================================================================
 * Task stacks
 * ========================================================================== */

static uint32_t high_task_stack[STACK_SIZE_WORDS];
static uint32_t low_task_1_stack[STACK_SIZE_WORDS];
static uint32_t low_task_2_stack[STACK_SIZE_WORDS];


/* ============================================================================
 * Task control blocks
 * ========================================================================== */

static nxt_tcb_t high_task_tcb;
static nxt_tcb_t low_task_1_tcb;
static nxt_tcb_t low_task_2_tcb;


/* ============================================================================
 * Test counters
 * ========================================================================== */

static volatile uint32_t high_task_iterations;
static volatile uint32_t low_task_1_iterations;
static volatile uint32_t low_task_2_iterations;


int __io_putchar(int ch)
{
    while (!(USART2->SR & USART_SR_TXE)) {
    }

    USART2->DR = (uint8_t)ch;

    return ch;
}

static void uart2_init(void)
{
    /* Enable GPIOA clock */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;

    /* Enable USART2 clock */
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;

    /* PA2 -> USART2_TX */
    GPIOA->MODER &= ~(3U << (2U * 2U));
    GPIOA->MODER |=  (2U << (2U * 2U));

    /* AF7 = USART2 */
    GPIOA->AFR[0] &= ~(0xFU << (4U * 2U));
    GPIOA->AFR[0] |=  (7U << (4U * 2U));

    /* Push-pull */
    GPIOA->OTYPER &= ~(1U << 2U);

    /* High speed */
    GPIOA->OSPEEDR |= (3U << (2U * 2U));

    /* Pull-up */
    GPIOA->PUPDR &= ~(3U << (2U * 2U));
    GPIOA->PUPDR |=  (1U << (2U * 2U));

    /*
     * 16 MHz / 115200 ≈ 138.89
     *
     * This assumes USART2 is actually clocked from
     * a 16 MHz APB1 clock.
     */
    USART2->BRR = 0x008B;

    /* Enable transmitter */
    USART2->CR1 |= USART_CR1_TE;

    /* Enable USART */
    USART2->CR1 |= USART_CR1_UE;
}

/* ============================================================================
 * High-priority task
 * ========================================================================== */

/**
 * @brief High-priority scheduler test task.
 *
 * Priority: 3
 *
 * The task runs, increments its counter, then delays for 100 ms.
 * While it is delayed, lower-priority tasks should execute.
 */
static void high_task(void *arg)
{
    (void)arg;

    while (1)
    {
        high_task_iterations++;

        /*
         * Give lower-priority tasks an opportunity to execute.
         */
        nxt_delay(HIGH_TASK_DELAY_MS);
    }
}


/* ============================================================================
 * Low-priority task 1
 * ========================================================================== */

/**
 * @brief Low-priority scheduler test task #1.
 *
 * Priority: 1
 *
 * This task has the same priority as low_task_2 and therefore exercises
 * the scheduler's equal-priority rotation policy.
 */
static void low_task_1(void *arg)
{
    (void)arg;

    while (1)
    {
        low_task_1_iterations++;

        nxt_delay(LOW_TASK_DELAY_MS);
    }
}


/* ============================================================================
 * Low-priority task 2
 * ========================================================================== */

/**
 * @brief Low-priority scheduler test task #2.
 *
 * Priority: 1
 *
 * Same priority as low_task_1.
 */
static void low_task_2(void *arg)
{
    (void)arg;

    while (1)
    {
        low_task_2_iterations++;

        nxt_delay(LOW_TASK_DELAY_MS);
    }
}


/* ============================================================================
 * SysTick
 * ========================================================================== */

void SysTick_Handler(void)
{
    nxt_kernel_tick();
}


/* ============================================================================
 * Main
 * ========================================================================== */

int main(void)
{
    uart2_init();

    printf("\r\n=== NxtCore Scheduler Test ===\r\n");

    printf("[1] SysTick init\r\n");

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick_Config failed\r\n");
        while (1) {}
    }

    printf("[2] NxtCore init\r\n");

    nxt_os_init();

    printf("[3] NxtCore init complete\r\n");

    printf("[4] Creating High Task\r\n");

    nxt_task_create(
        &high_task_tcb,
        high_task,
        NULL,
        (uint8_t *)"High Task",
        high_task_stack,
        STACK_SIZE_WORDS,
        HIGH_TASK_PRIORITY
    );

    printf("[5] Creating Low Task 1\r\n");

    nxt_task_create(
        &low_task_1_tcb,
        low_task_1,
        NULL,
        (uint8_t *)"Low Task 1",
        low_task_1_stack,
        STACK_SIZE_WORDS,
        LOW_TASK_PRIORITY
    );

    printf("[6] Creating Low Task 2\r\n");

    nxt_task_create(
        &low_task_2_tcb,
        low_task_2,
        NULL,
        (uint8_t *)"Low Task 2",
        low_task_2_stack,
        STACK_SIZE_WORDS,
        LOW_TASK_PRIORITY
    );

    printf("[7] All tasks created\r\n");

    printf("[8] Starting scheduler\r\n");

    nxt_os_start();

    printf("[9] ERROR: nxt_os_start returned!\r\n");

    while (1) {}
}
