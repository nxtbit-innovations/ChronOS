# NxtCore-SRT PendSV Context Switch

## 1. Purpose

`PendSV_Handler` is the low-level context-switch routine for NxtCore-SRT on the STM32F401RE (ARM Cortex-M4F).

Its responsibilities are to:

1. Save the outgoing task's software context.
2. Store the outgoing task's saved Process Stack Pointer (PSP) in its TCB.
3. Call `nxt_scheduler_pendsv_commit()` to select and commit the next task.
4. Restore the incoming task's software context.
5. Return from the exception so the processor restores the incoming task's hardware-stacked context.

The intended separation of responsibilities is:

- **PendSV assembly:** saves/restores CPU context.
- **Scheduler commit helper:** selects the next task and updates scheduler state.

## 2. Handler

```asm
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
```

## 3. Context-switch flow

1. PendSV begins in Handler mode.
2. The processor uses MSP for handler execution; the interrupted task's context is associated with PSP.
3. The handler saves `R4–R11` on the outgoing task's stack.
4. It saves the resulting PSP in the outgoing TCB.
5. It calls `nxt_scheduler_pendsv_commit()`.
6. The helper returns the selected TCB pointer in `R0`.
7. The handler loads the incoming task's saved SP, restores `R4–R11`, and updates PSP.
8. `BX LR` with a valid `EXC_RETURN` value triggers hardware exception return. The processor restores the incoming task's hardware-stacked registers.

## 4. Instruction-by-instruction explanation

### 4.1 Save the outgoing task's software context

```asm
mrs     r0, psp
stmdb   r0!, {r4-r11}
```

`MRS` reads PSP into `R0`.

`STMDB r0!, {r4-r11}` means *Store Multiple, Decrement Before*, with write-back. It allocates 32 bytes for eight 32-bit registers, saves `R4–R11`, and updates `R0` to the new stack position.

The hardware has already stacked the basic exception frame when the exception was entered:

- `R0–R3`
- `R12`
- `LR`
- `PC`
- `xPSR`

Thus, for a basic frame, the software-saved `R4–R11` region is immediately below the hardware frame.

### 4.2 Store the saved PSP in the outgoing TCB

```asm
ldr     r1, =nxt_current_tcb
ldr     r2, [r1]
cbz     r2, 1f
str     r0, [r2]
```

- `ldr r1, =nxt_current_tcb`: load the address of the global current-TCB pointer.
- `ldr r2, [r1]`: read the current TCB pointer.
- `cbz r2, 1f`: skip the store if there is no current TCB.
- `str r0, [r2]`: store the saved PSP at offset zero in the TCB.

This depends on `sp` being the first member of `nxt_tcb_t`:

```c
typedef struct nxt_tcb
{
    uint32_t *sp;
    /* Other members... */
} nxt_tcb_t;
```

Therefore, `[r2]` corresponds to `current_tcb->sp`.

The null check protects the outgoing save during a startup path where no task is current. It does **not** by itself make first-task startup safe; the commit helper must select a valid task and the selected TCB must contain a valid initialized stack.

### 4.3 Call the scheduler commit helper

```asm
push    {r3, lr}
bl      nxt_scheduler_pendsv_commit
pop     {r3, lr}
```

- `push {r3, lr}` temporarily saves two registers on MSP.
- `bl nxt_scheduler_pendsv_commit` calls the C scheduler helper.
- The helper is expected to return the selected TCB pointer in `R0`.
- `pop {r3, lr}` restores the saved values.

PendSV runs in Handler mode, so these ordinary handler stack operations use MSP, not the task's PSP.

The helper should have a clear contract: it chooses and commits a valid next task and returns its TCB pointer. It should not itself perform an exception return or unexpectedly change the active task stack.

Saving two registers also preserves eight-byte stack alignment if MSP was eight-byte aligned at handler entry. The platform's stack-alignment assumptions should be verified.

### 4.4 Load the incoming task's saved SP

```asm
ldr     r1, [r0]
```

`R0` is expected to hold the selected TCB pointer. Since `sp` is the first TCB member, this loads `next_tcb->sp` into `R1`.

The saved SP must point to the saved `R4–R11` area, not directly to the hardware exception frame.

### 4.5 Restore the incoming task's software context

```asm
ldmia   r1!, {r4-r11}
msr     psp, r1
```

`LDMIA` restores `R4–R11` and advances `R1` by 32 bytes. The updated value points to the incoming task's hardware exception frame.

`MSR PSP, R1` installs that value as the incoming task's PSP.

### 4.6 Return from the exception

```asm
dsb
isb
ldr     lr, =0xFFFFFFFD
bx      lr
```

- `DSB` waits for prior explicit memory accesses to complete.
- `ISB` synchronizes subsequent instruction execution with the updated architectural state.
- `0xFFFFFFFD` is an `EXC_RETURN` value specifying return to Thread mode, use of PSP, and a basic (non-FPU-extended) exception frame.
- `BX LR` triggers exception return, allowing hardware to restore `R0–R3`, `R12`, `LR`, `PC`, and `xPSR`.

The task resumes at its restored PC.

## 5. Stack layout

### 5.1 After a task has been interrupted and saved

Conceptually, from the lower address toward the higher address:

| Stack area | Size | Saved by |
|---|---:|---|
| `R4–R11` | 32 bytes | PendSV assembly |
| `R0–R3`, `R12`, `LR`, `PC`, `xPSR` | 32 bytes for a basic frame | Exception hardware |

The task's saved `sp` points to the `R4` slot. Restoring `R4–R11` advances the pointer to the hardware exception frame.

### 5.2 Initial task stack

The task-stack initializer must construct a stack that matches the layout expected by the restore path. In particular, the initial saved SP must point to the first saved software register (`R4`), followed by the synthetic hardware frame.

A newly created task and a previously interrupted task must present compatible layouts to the PendSV restore code.

If tasks are allowed to return, the initial stacked `LR` should point to a valid task-exit trampoline rather than relying on a zero return address.

## 6. Important design constraints

### 6.1 FPU context

The STM32F401RE uses a Cortex-M4F. This handler saves only `R4–R11` and always returns with `0xFFFFFFFD`, which specifies a basic exception frame.

If tasks use floating-point instructions, the RTOS must implement and validate the appropriate FPU context handling. Depending on the active context and exception frame, this can include saving/restoring `S16–S31` and handling extended exception frames and the relevant `EXC_RETURN` value. Do not assume this handler alone provides complete FPU context support.

### 6.2 First-task startup

When `nxt_current_tcb == NULL`, the outgoing task save is skipped. The scheduler helper must still return a valid first task, and that task's stack must have been initialized correctly. The handler currently has no explicit null check for the TCB returned in `R0`; a null return would cause an invalid memory access at `ldr r1, [r0]`.

### 6.3 Scheduler and ready-queue consistency

The assembly does not update task states, ready queues, ready bitmaps, time slices, or scheduler policy state. Those responsibilities belong to the scheduler commit helper and related kernel code.

The scheduler must consistently handle:

- The outgoing task remaining runnable versus blocking or terminating.
- Ready-queue membership and ready-bitmap updates.
- Priority selection and round-robin rotation.
- A valid idle task when no ordinary task is runnable.
- The distinction between the task currently executing and the task selected for the next context switch.

For priority round-robin scheduling, selecting a queue successor without advancing or rotating the queue may repeatedly select the same task. A task that is the only runnable task at the highest priority must not be bypassed in favor of a lower-priority task.

### 6.4 Interrupt masking and PendSV priority

PendSV is commonly assigned the lowest configurable exception priority so it runs after higher-priority interrupt work. Scheduler data must still be protected using a synchronization strategy appropriate to the kernel's interrupt model.

Do not add unconditional interrupt enabling to this handler without considering the previous interrupt-mask state and the scheduler's critical-section contract.

### 6.5 Stack alignment

Verify that the MSP is correctly aligned at the C call boundary and that each task's PSP and initial stack frame satisfy the Cortex-M ABI and exception-entry alignment requirements.

## 7. Suggested validation tests

Before relying on the handler, test at least:

1. **First-task startup:** start the scheduler when no task is currently running.
2. **Two-task switching:** repeatedly yield between two runnable tasks.
3. **Single runnable task:** ensure it continues running without switching to a lower-priority task.
4. **Blocked outgoing task:** block the running task and verify that it does not resume until it becomes runnable.
5. **Time-slice expiration:** verify that equal-priority tasks rotate as intended.
6. **Task exit:** return from a task entry function and verify the exit trampoline and cleanup path.
7. **Stack checking:** confirm stack watermark and overflow checks use the correct saved SP.
8. **Floating-point use:** if FPU support is claimed, run tasks that use floating-point registers and verify context preservation.
9. **Interrupt interaction:** trigger scheduling from interrupt-driven events and verify ready-queue and bitmap consistency.

## 8. Summary

The intended context-switch protocol is:

- **Save:** PendSV stores the outgoing task's software context and saved PSP.
- **Select/commit:** `nxt_scheduler_pendsv_commit()` selects a valid next task and maintains scheduler invariants.
- **Restore:** PendSV restores the incoming task's software context and PSP.
- **Resume:** exception return restores the hardware frame and resumes the task.

This structure is a sound basis for a Cortex-M context switch, but full correctness depends on the scheduler helper's queue/state contract, initial-task startup, stack alignment, task-exit handling, and explicit FPU-context support where required.
