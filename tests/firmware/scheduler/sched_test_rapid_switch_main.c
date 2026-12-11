/**
 * @file    sched_test_rapid_switch_main.c
 * @brief   Scheduler Test 08 - Rapid Wake/Sleep
 *
 * Coverage:
 *   - High-frequency context switching
 *   - Delay/block/wakeup
 *   - PendSV stress
 */

#include "stm32f401xe.h"

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_task.h"

#include <stdint.h>
#include <stdio.h>

#define STACK_SIZE_WORDS 512U
#define TEST_CYCLES      100U
#define TRACE_CAPTURE_SETTLE_TICKS 10000U

static uint32_t stack1[STACK_SIZE_WORDS];
static uint32_t stack2[STACK_SIZE_WORDS];
static uint32_t stack3[STACK_SIZE_WORDS];
static uint32_t stack4[STACK_SIZE_WORDS];
static uint32_t stack5[STACK_SIZE_WORDS];

static nxt_tcb_t tcb1;
static nxt_tcb_t tcb2;
static nxt_tcb_t tcb3;
static nxt_tcb_t tcb4;
static nxt_tcb_t tcb5;

static volatile uint32_t count1;
static volatile uint32_t count2;
static volatile uint32_t count3;
static volatile uint32_t count4;
static volatile uint32_t count5;

#define DEFINE_RAPID_TASK(NAME, TCB, COUNT, DELAY)                \
static void NAME(void *arg)                                      \
{                                                                 \
    (void)arg;                                                    \
    nxt_delay(TRACE_CAPTURE_SETTLE_TICKS);                        \
    printf("[TASK] " #NAME " started\r\n");                      \
    for (uint32_t cycle = 0U; cycle < TEST_CYCLES; ++cycle) {     \
        COUNT++;                                                  \
        nxt_delay(DELAY);                                         \
    }                                                             \
    if (nxt_task_suspend(&(TCB)) != NXT_KERNEL_OK) {              \
        printf("[ERROR] " #NAME " could not suspend\r\n");       \
    }                                                             \
    for (;;) {}                                                   \
}

DEFINE_RAPID_TASK(task1, tcb1, count1, 5U)
DEFINE_RAPID_TASK(task2, tcb2, count2, 10U)
DEFINE_RAPID_TASK(task3, tcb3, count3, 15U)
DEFINE_RAPID_TASK(task4, tcb4, count4, 20U)
DEFINE_RAPID_TASK(task5, tcb5, count5, 25U)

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

void SysTick_Handler(void)
{
    nxt_kernel_tick();
}

int main(void)
{
    uart2_init();

    printf("\r\n========================================\r\n");
    printf("NxtCore Scheduler Test 08\r\n");
    printf("Rapid Wake/Sleep Stress\r\n");
    printf("========================================\r\n");

    printf("[TEST] 5/10/15/20/25 ms delays\r\n");

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick configuration failed\r\n");
        while (1) {}
    }

    nxt_os_init();

    nxt_task_create(&tcb1, task1, NULL,
                    (uint8_t *)"Rapid1",
                    stack1, STACK_SIZE_WORDS, 1U);

    nxt_task_create(&tcb2, task2, NULL,
                    (uint8_t *)"Rapid2",
                    stack2, STACK_SIZE_WORDS, 1U);

    nxt_task_create(&tcb3, task3, NULL,
                    (uint8_t *)"Rapid3",
                    stack3, STACK_SIZE_WORDS, 2U);

    nxt_task_create(&tcb4, task4, NULL,
                    (uint8_t *)"Rapid4",
                    stack4, STACK_SIZE_WORDS, 2U);

    nxt_task_create(&tcb5, task5, NULL,
                    (uint8_t *)"Rapid5",
                    stack5, STACK_SIZE_WORDS, 3U);

    printf("[INIT] Starting scheduler\r\n");

    nxt_os_start();

    printf("[ERROR] Scheduler returned\r\n");

    while (1) {}
}
