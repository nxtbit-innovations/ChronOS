/**
 * @file    sched_test_priority_chain_main.c
 * @brief   Scheduler Test 06 - Multi-Level Priority Chain
 */

#include "stm32f401xe.h"

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_task.h"

#include <stdint.h>
#include <stdio.h>

#define STACK_SIZE_WORDS 512U
#define TEST_CYCLES 100U
#define TRACE_CAPTURE_SETTLE_TICKS 10000U

static uint32_t stack1[STACK_SIZE_WORDS];
static uint32_t stack2[STACK_SIZE_WORDS];
static uint32_t stack3[STACK_SIZE_WORDS];

static nxt_tcb_t tcb1;
static nxt_tcb_t tcb2;
static nxt_tcb_t tcb3;

static volatile uint32_t count1;
static volatile uint32_t count2;
static volatile uint32_t count3;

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

static void task_p1(void *arg)
{
    (void)arg;

    nxt_delay(TRACE_CAPTURE_SETTLE_TICKS);
    printf("[TASK] P1 started\r\n");

    for (uint32_t cycle = 0U; cycle < TEST_CYCLES; ++cycle) {
        count1++;
        nxt_delay(100U);
    }

    finish_task(&tcb1, "Priority 1");
}

static void task_p2(void *arg)
{
    (void)arg;

    nxt_delay(TRACE_CAPTURE_SETTLE_TICKS);
    printf("[TASK] P2 started\r\n");

    for (uint32_t cycle = 0U; cycle < TEST_CYCLES; ++cycle) {
        count2++;
        nxt_delay(150U);
    }

    finish_task(&tcb2, "Priority 2");
}

static void task_p3(void *arg)
{
    (void)arg;

    nxt_delay(TRACE_CAPTURE_SETTLE_TICKS);
    printf("[TASK] P3 started\r\n");

    for (uint32_t cycle = 0U; cycle < TEST_CYCLES; ++cycle) {
        count3++;
        nxt_delay(200U);
    }

    finish_task(&tcb3, "Priority 3");
}

void SysTick_Handler(void)
{
    nxt_kernel_tick();
}

int main(void)
{
    uart2_init();

    printf("\r\n========================================\r\n");
    printf("NxtCore Scheduler Test 06\r\n");
    printf("Multi-Level Priority Chain\r\n");
    printf("========================================\r\n");

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick configuration failed\r\n");
        while (1) {}
    }

    nxt_os_init();

    nxt_task_create(
        &tcb1, task_p1, NULL,
        (uint8_t *)"Priority 1",
        stack1, STACK_SIZE_WORDS, 1U
    );

    nxt_task_create(
        &tcb2, task_p2, NULL,
        (uint8_t *)"Priority 2",
        stack2, STACK_SIZE_WORDS, 2U
    );

    nxt_task_create(
        &tcb3, task_p3, NULL,
        (uint8_t *)"Priority 3",
        stack3, STACK_SIZE_WORDS, 3U
    );

    printf("[INIT] Starting scheduler\r\n");

    nxt_os_start();

    printf("[ERROR] Scheduler returned\r\n");

    while (1) {}
}
