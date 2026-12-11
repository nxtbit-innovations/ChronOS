/**
 * @file    sched_test_mixed_work_load_main.c
 * @brief   Scheduler Test 10 - Mixed Workload
 *
 * Simulates a small embedded application:
 *
 *   Sensor       P3
 *   Communication P3
 *   Control      P2
 *   Logger       P1
 *   Background   P1
 *
 * Coverage:
 *   - Mixed priorities
 *   - Mixed execution periods
 *   - Preemption
 *   - Delay/wakeup
 *   - Equal-priority scheduling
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

static uint32_t sensor_stack[STACK_SIZE_WORDS];
static uint32_t comm_stack[STACK_SIZE_WORDS];
static uint32_t control_stack[STACK_SIZE_WORDS];
static uint32_t logger_stack[STACK_SIZE_WORDS];
static uint32_t background_stack[STACK_SIZE_WORDS];

static nxt_tcb_t sensor_tcb;
static nxt_tcb_t comm_tcb;
static nxt_tcb_t control_tcb;
static nxt_tcb_t logger_tcb;
static nxt_tcb_t background_tcb;

static volatile uint32_t sensor_count;
static volatile uint32_t comm_count;
static volatile uint32_t control_count;
static volatile uint32_t logger_count;
static volatile uint32_t background_count;

static void finish_workload_task(nxt_tcb_t *tcb, const char *name)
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

static void sensor_task(void *arg)
{
    (void)arg;

    nxt_delay(TRACE_CAPTURE_SETTLE_TICKS);
    printf("[TASK] SENSOR started P3\r\n");

    while (sensor_count < TEST_CYCLES) {
        sensor_count++;
        nxt_delay(10U);
    }

    finish_workload_task(&sensor_tcb, "Sensor");
}

static void communication_task(void *arg)
{
    (void)arg;

    nxt_delay(TRACE_CAPTURE_SETTLE_TICKS);
    printf("[TASK] COMM started P3\r\n");

    while (comm_count < TEST_CYCLES) {
        comm_count++;
        nxt_delay(25U);
    }

    finish_workload_task(&comm_tcb, "Communication");
}

static void control_task(void *arg)
{
    (void)arg;

    nxt_delay(TRACE_CAPTURE_SETTLE_TICKS);
    printf("[TASK] CONTROL started P2\r\n");

    while (control_count < TEST_CYCLES) {
        control_count++;
        nxt_delay(5U);
    }

    finish_workload_task(&control_tcb, "Control");
}

static void logger_task(void *arg)
{
    (void)arg;

    nxt_delay(TRACE_CAPTURE_SETTLE_TICKS);
    printf("[TASK] LOGGER started P1\r\n");

    while (logger_count < TEST_CYCLES) {
        logger_count++;
        nxt_delay(50U);
    }

    finish_workload_task(&logger_tcb, "Logger");
}

static void background_task(void *arg)
{
    (void)arg;

    nxt_delay(TRACE_CAPTURE_SETTLE_TICKS);
    printf("[TASK] BACKGROUND started P1\r\n");

    while (background_count < TEST_CYCLES) {
        background_count++;
        nxt_delay(100U);
    }

    finish_workload_task(&background_tcb, "Background");
}

void SysTick_Handler(void)
{
    nxt_kernel_tick();
}

int main(void)
{
    uart2_init();

    printf("\r\n========================================\r\n");
    printf("NxtCore Scheduler Test 10\r\n");
    printf("Mixed Embedded Workload\r\n");
    printf("========================================\r\n");

    printf("[WORKLOAD]\r\n");
    printf("  SENSOR     P3 / 10ms\r\n");
    printf("  COMM       P3 / 25ms\r\n");
    printf("  CONTROL    P2 / 5ms\r\n");
    printf("  LOGGER     P1 / 50ms\r\n");
    printf("  BACKGROUND P1 / 100ms\r\n");

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick configuration failed\r\n");
        while (1) {}
    }

    nxt_os_init();

    nxt_task_create(
        &sensor_tcb,
        sensor_task,
        NULL,
        (uint8_t *)"Sensor",
        sensor_stack,
        STACK_SIZE_WORDS,
        3U
    );

    nxt_task_create(
        &comm_tcb,
        communication_task,
        NULL,
        (uint8_t *)"Communication",
        comm_stack,
        STACK_SIZE_WORDS,
        3U
    );

    nxt_task_create(
        &control_tcb,
        control_task,
        NULL,
        (uint8_t *)"Control",
        control_stack,
        STACK_SIZE_WORDS,
        2U
    );

    nxt_task_create(
        &logger_tcb,
        logger_task,
        NULL,
        (uint8_t *)"Logger",
        logger_stack,
        STACK_SIZE_WORDS,
        1U
    );

    nxt_task_create(
        &background_tcb,
        background_task,
        NULL,
        (uint8_t *)"Background",
        background_stack,
        STACK_SIZE_WORDS,
        1U
    );

    printf("[INIT] All workload tasks created\r\n");
    printf("[INIT] Starting scheduler\r\n");

    nxt_os_start();

    printf("[ERROR] Scheduler returned\r\n");

    while (1) {}
}
