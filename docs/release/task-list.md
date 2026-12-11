# NxtCore RTOS Release Roadmap

> **Project:** NxtCore-SRT
> **Current status:** Pre-release hardening

---

# Status Legend

* ✅ Completed in source
* 🚧 Implemented but incomplete or not release-proven
* ⏳ Planned
* ❌ Not started

---

# Current Baseline

These capabilities exist in the current source tree. They are not all proven
on hardware yet.

| Status | Capability |
| ------ | ---------- |
| ✅ | Kernel initialization and start |
| ✅ | Critical sections and SysTick |
| ✅ | Idle task |
| ✅ | Static task creation and initial stack frame |
| ✅ | Task delay, yield, suspend, and resume paths |
| ✅ | Fixed priority and priority Round Robin scheduling |
| ✅ | Ready, delay, and suspended lists |
| ✅ | Cortex-M4 PSP, SVC, and PendSV implementation |
| ✅ | Stack overflow and watermark checks |
| ✅ | Intrusive-list ownership checks |
| ✅ | Timeout-list ownership checks |
| ✅ | STM32F401 RAM-range validation hook |
| ✅ | Binary and counting semaphore objects |
| ✅ | Mutex and mutex timeout path |
| ✅ | Event flags |
| ✅ | Fixed-size queue primitives |
| ✅ | One-shot and periodic software timers |
| ✅ | Object registry infrastructure |
| ✅ | Trace hooks and RTT integration |
| ✅ | Static NxtTest infrastructure |
| ✅ | Scheduler and list test registration |

---

# Completed Implementation Checklist

These items are complete in the current source or build configuration. They
are implementation milestones, not proof of production readiness.

* [x] Static task creation and initial ARM stack-frame setup.
* [x] Fixed-priority and priority Round Robin scheduler paths.
* [x] Task delay, yield, suspend, and resume API paths.
* [x] Intrusive-list ownership tracking and safe detached-node cleanup.
* [x] Scheduler ready/delay queue ownership checks.
* [x] Timeout removal checks for active, owned timeout nodes.
* [x] Task-delete syscall/API routing and scheduler/object removal path.
* [x] STM32F401 port memory-range validation hook.
* [x] Separate scheduler test source files and list test registration.
* [x] Debug firmware build and link after the hardening changes.

---

# Phase 0 - Scope and Release Contract

**Goal:** Freeze what the first production release promises.

* [ ] Decide whether release 0.1 supports static tasks only.
* [ ] Decide whether dynamic memory, MPU, FPU context switching, and TrustZone
  are outside the first release.
* [ ] Define task states and every legal state transition.
* [ ] Define ownership rules for TCBs, stacks, kernel objects, and wait nodes.
* [ ] Define ISR-safe APIs and APIs that are thread-only.
* [ ] Define timeout units, tick wraparound behavior, and callback context.
* [ ] Mark unsupported APIs as unsupported instead of silently incomplete.

**Exit criteria:** Public API and configuration behavior are documented and
there are no ambiguous lifecycle or ownership rules.

---

# Phase 1 - Kernel and Scheduler Correctness

**Goal:** Make task lifecycle and context switching safe.

* [ ] Implement deferred task reaping.
* [ ] Complete deletion for READY, RUNNING, DELAYED, SUSPENDED, and
  object-blocked tasks.
* [ ] Remove deleted tasks from every scheduler and wait-object list.
* [ ] Reuse static task slots safely after deletion, if static reuse is promised.
* [ ] Make task creation transactional with complete rollback on failure.
* [ ] Add a stable public task-state query API.
* [ ] Preserve interrupt state across PendSV.
* [ ] Validate PSP/MSP selection and SVC return behavior.
* [ ] Add compile-time checks for TCB stack-pointer layout assumptions.
* [ ] Define and test task-entry return behavior.
* [ ] Add scheduler state-transition assertions.
* [ ] Add scheduler lock behavior or explicitly defer it from the release API.

**Exit criteria:** Repeated create, run, delay, suspend, resume, yield, and
delete cycles do not corrupt queues or resume deleted tasks.

---

# Phase 2 - Synchronization and Timing

**Goal:** Make all blocking and wakeup paths deterministic.

* [ ] Complete semaphore wait-list insertion and wakeup.
* [ ] Complete semaphore timeout setup and cancellation.
* [ ] Clear wait state exactly once after semaphore wakeup or timeout.
* [ ] Ensure higher-priority waiters preempt when released.
* [ ] Validate mutex waiters, timeout cancellation, and recursive behavior.
* [ ] Validate event-flag waiters, timeout cancellation, and clear behavior.
* [ ] Define timer callback execution context and ISR restrictions.
* [ ] Test timeout cancellation and expiry without stale list nodes.
* [ ] Test tick wraparound near `UINT32_MAX`.
* [ ] Implement queue and mailbox blocking/timeouts, or remove those claims
  from the production API.
* [ ] Add ISR-safe semaphore/queue APIs only with documented interrupt rules.

**Exit criteria:** Every blocking primitive wakes exactly once, returns the
correct status, cancels its timeout correctly, and leaves no stale wait node.

---

# Phase 3 - Syscalls, Objects, and Memory Safety

**Goal:** Prevent malformed or unauthorized user calls from corrupting the
kernel.

* [ ] Validate the syscall request address before reading `magic`, `version`,
  or `size`.
* [ ] Validate all nested pointers before dereferencing them.
* [ ] Validate pointer alignment, size, overflow, read/write access, and memory
  region.
* [ ] Allow valid writable uninitialized storage for create calls.
* [ ] Validate existing object magic, type, owner, permissions, and deleted
  state.
* [ ] Initialize the object registry during kernel initialization.
* [ ] Make object registration and destruction transactional.
* [x] Define the port memory-validation contract for the current STM32F401
  target. Add and validate a contract for each future supported MCU.
* [ ] Test null, unaligned, flash, peripheral, kernel, and overflowing
  pointers.
* [ ] Ensure unsupported syscalls return explicit error codes.

**Exit criteria:** Invalid calls return controlled errors and never cause a
kernel memory fault, list corruption, or unauthorized object access.

---

# Phase 4 - Test, Build, and Diagnostics

**Goal:** Produce repeatable evidence for the kernel behavior.

* [ ] Add host-side unit tests with CTest.
* [ ] Add architecture-independent scheduler model tests.
* [ ] Keep STM32 target tests for SVC, PendSV, SysTick, DWT, and stack behavior.
* [ ] Separate NxtTest from production artifacts.
* [ ] Reset scheduler, timeout, object, task, tick, and test state between
  target tests.
* [ ] Ensure repeated NxtTest execution does not leak TCBs or wait nodes.
* [ ] Move `tests/untis` to `tests/unit`.
* [ ] Fix list tests to expect removed nodes to have `owner`, `next`, and `prev`
  cleared.
* [ ] Add wrong-list, double-remove, duplicate-insert, null, and boundary list
  tests.
* [ ] Add negative tests for every public API.
* [ ] Add scheduler stress, starvation, fairness, and long-duration tests.
* [ ] Add trace-event sequence checks for switch, block, wake, and timeout.
* [ ] Add Debug, Release, host-sanitizer, and target CI builds.
* [ ] Treat release-critical compiler warnings as errors.
* [ ] Add flash, RAM, stack, timing, and task-count budget checks.

**Exit criteria:** Tests run automatically, can be repeated, and fail the build
when an assertion or resource budget fails.

---

# Phase 5 - Release Qualification

**Goal:** Prove the release candidate on real hardware.

* [ ] Run first-task launch on STM32F401.
* [ ] Run equal-priority yield and Round Robin tests.
* [ ] Run higher-priority preemption tests.
* [ ] Run delay, timeout, wakeup, suspend, and resume tests.
* [ ] Run task self-delete and delete-another-task tests.
* [ ] Run invalid-pointer and invalid-object tests.
* [ ] Run stack overflow and stack watermark tests.
* [ ] Run tick-wraparound tests.
* [ ] Run repeated task create/delete cycles.
* [x] Run a minimum 24-hour hardware soak test with the current `main.c`
  application; recorded duration: 3 days.
* [ ] Record flash, RAM, stack, timing, and maximum-task measurements.
* [ ] Review and close all critical and high-severity findings.
* [ ] Produce release notes, known limitations, supported-port documentation,
  and a test report.

**Exit criteria:** No unexplained fault, lockup, lost wakeup, starvation,
queue corruption, or resource leak occurs during qualification.

---

# First Pre-Release Requirements

These are the minimum P0 requirements before the first release candidate can
be built or tagged. Complete them in this order.

1. **Freeze the release contract**
   * Static versus dynamic task ownership is documented.
   * Unsupported APIs return explicit errors.
   * Task states, timeout units, ISR rules, and callback context are defined.

2. **Complete task lifecycle**
   * Task creation rolls back completely on failure.
   * Task deletion handles every supported state.
   * Running-task deletion uses deferred reaping.
   * Deleted TCBs cannot be selected or resumed.

3. **Prove context switching**
   * PendSV preserves registers, PSP, stack alignment, and interrupt state.
   * SVC correctly handles PSP callers and returns to the correct task.
   * Yield, delay, preemption, and first-task launch pass on STM32 hardware.

4. **Complete synchronization**
   * Semaphore wakeup and timeout behavior is complete.
   * Mutex and event-flag timeout paths leave no stale nodes.
   * Queue/mailbox timeout claims are implemented or removed.

5. **Complete syscall safety**
   * Request pointers are validated before dereference.
   * Create calls accept valid writable storage.
   * Existing object calls validate identity, ownership, permissions, size, and
     memory range.
   * Invalid-pointer tests pass without kernel faults.

6. **Make tests repeatable**
   * Host and scheduler-model tests run in CI.
   * Target test fixtures reset all kernel state.
   * NxtTest is excluded from production artifacts.
   * List, scheduler, task, timeout, synchronization, and negative tests pass.

7. **Run release qualification**
   * Debug and Release builds pass.
   * Resource budgets are documented.
   * [x] Hardware soak testing passed for 3 days with the current `main.c`
     application; full release test-matrix soak remains open.
   * No critical or high-severity findings remain open.

---

# Post-Release Features

These should not block the first static-task production release unless the
product requires them:

* Dynamic task allocation and deletion.
* Priority inheritance.
* Scheduler lock.
* Tickless idle.
* FPU context switching.
* MPU and TrustZone support.
* Message buffers and stream buffers.
* SMP, EDF, and Rate Monotonic Scheduling.
* Power management and dynamic frequency scaling.
