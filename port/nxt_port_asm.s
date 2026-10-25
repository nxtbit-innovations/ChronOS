.syntax unified
.cpu    cortex-m4
.thumb


.extern nxt_current_tcb
.extern nxt_next_tcb
.extern nxt_panic_hardfault_handler_c
.extern nxt_scheduler_pendsv_commit

.global SVC_Handler 
.type SVC_Handler,%function

.global PendSV_Handler
.type PendSV_Handler,%function

.global HardFault_Handler
.type HardFault_Handler,%function

.global nxt_start_first_task
.type   nxt_start_first_task, %function

SVC_Handler:
    /* Preserve the original EXC_RETURN and pass it to C */
    mov r4, lr

    /* Determine which stack holds the saved exception frame */
    tst lr, #4        /* EXC_RETURN bit 2 check */
    ite eq
    mrseq r0, msp
    mrsne r0, psp

    mov r1, r4

    /* Preserve the original EXC_RETURN across the C call */
    push {r4, lr}

    /* Enter the C handler */
    bl nxt_svc_handler_c

    /* Restore the original EXC_RETURN */
    pop {r4, lr}

    /* Return to the interrupted context */
    bx lr

.size SVC_Handler, .-SVC_Handler

#if 1
PendSV_Handler:
    /* Save outgoing task's software context. */
    mrs     r0, psp
    stmdb   r0!, {r4-r11}

    /* Save the outgoing PSP into its TCB. */
    ldr     r1, =nxt_current_tcb
    ldr     r2, [r1]
    cbz     r2, 1f
    str     r0, [r2]

1:
    /* Call scheduler commit helper using MSP. */
    push    {r3, lr}
    bl      nxt_scheduler_pendsv_commit
    pop     {r3, lr}

    /* r0 is the selected TCB; its first field is sp. */
    ldr     r1, [r0]

    /* Restore the selected task's software context. */
    ldmia   r1!, {r4-r11}

    /* Restore PSP to the hardware exception frame. */
    msr     psp, r1

    dsb
    isb

    /* Basic frame: return to Thread mode using PSP. */
    ldr     lr, =0xFFFFFFFD
    bx      lr

.size PendSV_Handler, .-PendSV_Handler
#else
PendSV_Handler:
    cpsid i
    /* -----------------------------------------------------
    * 1. Save context of CURRENT task
    * ----------------------------------------------------- */
    mrs r0, psp                    /* r0 = PSP */

    stmdb r0!, {r4-r11}            /* save callee regs */

    /* Save updated PSP into current TCB */
    ldr r1, =nxt_current_tcb      
    ldr r2, [r1]                   /* r2 = current_tcb */
    str r0, [r2]                   /* tcb->sp = r0 */

    /* -----------------------------------------------------
    * 2. Load NEXT task context
    * ----------------------------------------------------- */
    ldr r1, =nxt_next_tcb
    ldr r2, [r1]                   /* r2 = next_tcb */

    ldr r0, [r2]                   /* r0 = next_tcb->sp */

    /* restore r4-r11 */
    ldmia r0!, {r4-r11}

    /* update PSP */
    msr psp, r0

    /* -----------------------------------------------------
    * 3. Switch current task pointer
    * ----------------------------------------------------- */
    ldr r1, =nxt_current_tcb
    ldr r0, =nxt_next_tcb
    ldr r0, [r0]
    str r0, [r1]

    cpsie i
    /* -----------------------------------------------------
    * 4. Return to thread mode using PSP
    * ----------------------------------------------------- */
    mov lr, #0xFFFFFFFD
    bx lr

.size PendSV_Handler, .-PendSV_Handler
#endif

HardFault_Handler:
    tst lr, #4      // check EXC_RETURN bit 2
    ite eq 
    mrseq r0, msp   // if 0 -> MSP
    mrsne r0, psp   // if 1 -> PSP
    b nxt_panic_hardfault_handler_c

.size HardFault_Handler, .-HardFault_Handler

nxt_start_first_task:
    /* -----------------------------------------------------
    * Load current TCB pointer
    * ----------------------------------------------------- */
    ldr r0, =nxt_current_tcb
    ldr r0, [r0]

    /* -----------------------------------------------------
    * Load SP from TCB->sp (offset 0)
    * ----------------------------------------------------- */
    ldr r1, [r0]          /* r1 = tcb->sp */

    /* -----------------------------------------------------
    * Restore R4-R11 from task stack
    * ----------------------------------------------------- */
    ldmia r1!, {r4-r11}

    /* -----------------------------------------------------
    * Update PSP
    * ----------------------------------------------------- */
    msr psp, r1

    /* -----------------------------------------------------
    * Switch to PSP (thread mode)
    * ----------------------------------------------------- */
    movs r2, #2
    msr control, r2
    isb

    /* -----------------------------------------------------
    * Return to thread mode (EXC_RETURN)
    * ----------------------------------------------------- */
    ldr lr, =0xFFFFFFFD
    bx lr