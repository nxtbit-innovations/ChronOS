.syntax unified
.cpu    cortex-m4
.thumb


.extern nxt_current_tcb
.extern nxt_nxt_tcb

.global SVC_Handler 
.type SVC_Handler,%function

.global PendSV_Handler
.type PendSV_Handler,%function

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

PendSV_Handler:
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

    /* -----------------------------------------------------
    * 4. Return to thread mode using PSP
    * ----------------------------------------------------- */
    mov lr, #0xFFFFFFFD
    bx lr

.size PendSV_Handler, .-PendSV_Handler