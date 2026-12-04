/**
 * @file    mutex_test_contention_main.c
 * @brief   Mutex Test 02 - Contention and Blocking
 *
 * Coverage:
 *   - Mutex creation
 *   - Mutex lock
 *   - Mutex contention
 *   - Blocking on mutex
 *   - Mutex ownership transfer
 *   - Task wake-up after mutex release
 *   - Mutex unlock
 *
 * Expected sequence:
 *
 *   MutexOwner:
 *       lock mutex
 *       hold mutex
 *       unlock mutex
 *
 *   MutexWaiter:
 *       attempt lock
 *       BLOCK while mutex is owned
 *       wake after owner releases mutex
 *       continue with mutex ownership
 *       unlock mutex
 */

#include "stm32f401xe.h"

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_task.h"
#include "nxt_mutex.h"
#include "nxt_object.h"

#include <stdint.h>
#include <stdio.h>

#define STACK_SIZE_WORDS       512U

#define OWNER_PRIORITY         3U
#define WAITER_PRIORITY        1U

#define OWNER_HOLD_MS          100U
#define WAITER_START_DELAY_MS  20U

static uint32_t owner_stack[STACK_SIZE_WORDS];
static uint32_t waiter_stack[STACK_SIZE_WORDS];

static nxt_tcb_t owner_tcb;
static nxt_tcb_t waiter_tcb;

static nxt_mutex_t test_mutex;

static volatile uint32_t owner_lock_status;
static volatile uint32_t owner_unlock_status;
static volatile uint32_t waiter_lock_status;
static volatile uint32_t waiter_unlock_status;

int __io_putchar(int ch)
{
    while (!(USART2->SR & USART_SR_TXE)) {
    }

    USART2->DR = (uint8_t)ch;

    return ch;
}

static void uart2_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;

    GPIOA->MODER &= ~(3U << (2U * 2U));
    GPIOA->MODER |=  (2U << (2U * 2U));

    GPIOA->AFR[0] &= ~(0xFU << (4U * 2U));
    GPIOA->AFR[0] |=  (7U << (4U * 2U));

    GPIOA->OTYPER &= ~(1U << 2U);
    GPIOA->OSPEEDR |= (3U << (2U * 2U));

    GPIOA->PUPDR &= ~(3U << (2U * 2U));
    GPIOA->PUPDR |=  (1U << (2U * 2U));

    USART2->BRR = 0x008B;
    USART2->CR1 |= USART_CR1_TE;
    USART2->CR1 |= USART_CR1_UE;
}

static void owner_task(void *arg)
{
    nxt_api_status_t status;

    (void)arg;

    printf("[TASK] MutexOwner started\r\n");

    printf("[OWNER] Locking mutex\r\n");

    status = nxt_mutex_lock(&test_mutex, NXT_NO_WAIT);

    owner_lock_status = (uint32_t)status;

    if (status != NXT_SYSCALL_OK) {
        printf("[OWNER] Lock failed: %lu\r\n",
               (unsigned long)status);

        while (1) {
        }
    }

    printf("[OWNER] Mutex acquired\r\n");

    /*
     * Keep the mutex owned while the lower-priority waiter
     * attempts to acquire it.
     */
    printf("[OWNER] Holding mutex for %lu ms\r\n",
           (unsigned long)OWNER_HOLD_MS);

    nxt_delay(OWNER_HOLD_MS);

    printf("[OWNER] Unlocking mutex\r\n");

    status = nxt_mutex_unlock(&test_mutex);

    owner_unlock_status = (uint32_t)status;

    if (status != NXT_SYSCALL_OK) {
        printf("[OWNER] Unlock failed: %lu\r\n",
               (unsigned long)status);

        while (1) {
        }
    }

    printf("[OWNER] Mutex released\r\n");

    while (1) {
        nxt_delay(1000U);
    }
}

static void waiter_task(void *arg)
{
    nxt_api_status_t status;

    (void)arg;

    printf("[TASK] MutexWaiter started\r\n");

    /*
     * Give the owner enough time to acquire the mutex before
     * attempting the lock.
     */
    nxt_delay(WAITER_START_DELAY_MS);

    printf("[WAITER] Attempting mutex lock\r\n");

    /*
     * The owner still holds the mutex, so this task must block.
     *
     * Ownership should be transferred directly to this task
     * when the owner performs the final unlock.
     */
    status = nxt_mutex_lock(&test_mutex, NXT_WAIT_FOREVER);

    waiter_lock_status = (uint32_t)status;

    if (status != NXT_SYSCALL_OK) {
        printf("[WAITER] Lock failed: %lu\r\n",
               (unsigned long)status);

        while (1) {
        }
    }

    printf("[WAITER] Mutex acquired after blocking\r\n");

    printf("[WAITER] Unlocking mutex\r\n");

    status = nxt_mutex_unlock(&test_mutex);

    waiter_unlock_status = (uint32_t)status;

    if (status != NXT_SYSCALL_OK) {
        printf("[WAITER] Unlock failed: %lu\r\n",
               (unsigned long)status);

        while (1) {
        }
    }

    printf("[WAITER] Mutex released\r\n");

    while (1) {
        nxt_delay(1000U);
    }
}

void SysTick_Handler(void)
{
    nxt_kernel_tick();
}

int main(void)
{
    nxt_api_status_t status;

    uart2_init();

    printf("\r\n========================================\r\n");
    printf("NxtCore Mutex Test 02\r\n");
    printf("Contention and Blocking\r\n");
    printf("========================================\r\n");

    printf("[INIT] Configuring SysTick\r\n");

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick configuration failed\r\n");

        while (1) {
        }
    }

    printf("[INIT] Initializing NxtCore\r\n");

    nxt_os_init();

    printf("[INIT] Creating mutex\r\n");

    status = nxt_mutex_create(&test_mutex);

    if (status != NXT_SYSCALL_OK) {
        printf("[ERROR] Mutex creation failed: %lu\r\n",
               (unsigned long)status);

        while (1) {
        }
    }

    if (nxt_object_set_shared(&test_mutex.obj_header) != NXT_KERNEL_OK) {
        while (1) {
        }
    }

    printf("[INIT] Mutex created\r\n");

    printf("[INIT] Creating MutexOwner P=%u\r\n",
           OWNER_PRIORITY);

    status = nxt_task_create(
        &owner_tcb,
        owner_task,
        NULL,
        (uint8_t *)"MutexOwner",
        owner_stack,
        STACK_SIZE_WORDS,
        OWNER_PRIORITY
    );

    if (status != NXT_SYSCALL_OK) {
        printf("[ERROR] Owner task creation failed: %lu\r\n",
               (unsigned long)status);

        while (1) {
        }
    }

    printf("[INIT] Creating MutexWaiter P=%u\r\n",
           WAITER_PRIORITY);

    status = nxt_task_create(
        &waiter_tcb,
        waiter_task,
        NULL,
        (uint8_t *)"MutexWaiter",
        waiter_stack,
        STACK_SIZE_WORDS,
        WAITER_PRIORITY
    );

    if (status != NXT_SYSCALL_OK) {
        printf("[ERROR] Waiter task creation failed: %lu\r\n",
               (unsigned long)status);

        while (1) {
        }
    }

    printf("[INIT] Starting scheduler\r\n");

    nxt_os_start();

    printf("[ERROR] Scheduler returned\r\n");

    while (1) {
    }
}
