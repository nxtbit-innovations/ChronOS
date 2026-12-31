/**
 * @file    sched_test_preemption_main.c
 * @brief   Scheduler Test 03 - Priority Preemption
 *
 * Coverage:
 *   - Higher-priority wake-up
 *   - Preemption
 *   - Context switching
 */

#include "stm32f401xe.h"

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_task.h"

#include <stdint.h>
#include <stdio.h>

#define STACK_SIZE_WORDS  512U
#define TEST_PREEMPTIONS  101U
#define TRACE_CAPTURE_SETTLE_TICKS 10000U

#define HIGH_PRIORITY     3U
#define LOW_PRIORITY      1U

static uint32_t high_stack[STACK_SIZE_WORDS];
static uint32_t low_stack[STACK_SIZE_WORDS];

static nxt_tcb_t high_tcb;
static nxt_tcb_t low_tcb;

static volatile uint32_t high_count;
static volatile uint32_t low_count;

static void finish_task(nxt_tcb_t *tcb, const char *name)
{
    if (nxt_task_suspend(tcb) != NXT_KERNEL_OK) {
        printf("[ERROR] %s could not suspend\r\n", name);
    }

    for (;;) {}
}

int __io_putchar(int ch)
{
    while (!(USART2->SR & USART_SR_TXE)) {}
    USART2->DR = (uint8_t)ch;
    return ch;
}

static void uart2_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;

    GPIOA->MODER &= ~(3U << 4U);
    GPIOA->MODER |=  (2U << 4U);

    GPIOA->AFR[0] &= ~(0xFU << 8U);
    GPIOA->AFR[0] |=  (7U << 8U);

    GPIOA->OTYPER &= ~(1U << 2U);
    GPIOA->OSPEEDR |= (3U << 4U);

    GPIOA->PUPDR &= ~(3U << 4U);
    GPIOA->PUPDR |=  (1U << 4U);

    USART2->BRR = 0x008B;
    USART2->CR1 |= USART_CR1_TE;
    USART2->CR1 |= USART_CR1_UE;
}

static void high_task(void *arg)
{
    (void)arg;

    nxt_delay(TRACE_CAPTURE_SETTLE_TICKS);
    printf("[TASK] HIGH started\r\n");

    while (high_count < TEST_PREEMPTIONS) {
        high_count++;

        nxt_delay(100U);
    }

    finish_task(&high_tcb, "High");
}

static void low_task(void *arg)
{
    (void)arg;

    nxt_delay(TRACE_CAPTURE_SETTLE_TICKS);
    printf("[TASK] LOW started\r\n");

    while (high_count < TEST_PREEMPTIONS) {
        low_count++;
    }

    finish_task(&low_tcb, "Low");
}

void SysTick_Handler(void)
{
    nxt_kernel_tick();
}

int main(void)
{
    uart2_init();

    printf("\r\n========================================\r\n");
    printf("NxtCore Scheduler Test 03\r\n");
    printf("Priority Preemption\r\n");
    printf("========================================\r\n");

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick configuration failed\r\n");
        while (1) {}
    }

    nxt_os_init();

    printf("[INIT] HIGH priority=%u\r\n", HIGH_PRIORITY);
    printf("[INIT] LOW priority=%u\r\n", LOW_PRIORITY);

    nxt_task_create(
        &high_tcb, high_task, NULL,
        (uint8_t *)"High",
        high_stack, STACK_SIZE_WORDS,
        HIGH_PRIORITY
    );

    nxt_task_create(
        &low_tcb, low_task, NULL,
        (uint8_t *)"Low",
        low_stack, STACK_SIZE_WORDS,
        LOW_PRIORITY
    );

    printf("[INIT] Starting scheduler\r\n");

    nxt_os_start();

    printf("[ERROR] Scheduler returned\r\n");

    while (1) {}
}
