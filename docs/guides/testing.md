# NxtCore-SRT Testing

## 1. Overview

Testing is a fundamental part of NxtCore-SRT development.

Because NxtCore is a real-time operating system, testing must cover both functional correctness and system behavior.

The project includes the `nxtTest` module for organizing and executing NxtCore tests.

## 2. Testing Objectives

Testing should verify:

* Functional correctness
* API behavior
* Scheduler behavior
* Task state transitions
* Synchronization behavior
* IPC behavior
* Timer behavior
* System-call behavior
* Configuration behavior
* Error handling
* Architecture-specific behavior
* Regression behavior

## 3. Test Organization

The test module is organized into functional areas.

```text
modules/nxtTest/
├── core/
├── include/
├── integration/
├── tests/
│   ├── event_flags/
│   ├── mutex/
│   ├── scheduler/
│   ├── security/
│   ├── task/
│   └── timer/
└── transport/
    └── rtt/
```

Standalone target images live in `tests/firmware/`, trace scenario specifications
live in `tests/specifications/`, and host CTest regressions live in `tests/ctest/`.

Run the host suite from `Test-Proj` with a native C compiler:

```sh
cmake -S nxtCore/tests/ctest -B build/HostTests -G Ninja
cmake --build build/HostTests
ctest --test-dir build/HostTests --output-on-failure
```

Use **NxCore: Run Hardware Test** or **NxCore: Run Hardware Regression Suite**
from the workspace tasks to exercise the target and validate its trace.
Use **NxCore: Run Saleae Benchmark Pipeline** for GPIO timing captures. Record the
firmware build, board clock, wiring, capture sample rate and workload alongside
the timing report.

### Panic diagnostics on hardware

Configure a dedicated Debug build with `-DNXT_COMPONENT_TEST=panic` and build
`test_panic_assert` and `test_panic_hardfault`. These images intentionally
stop the kernel and are run separately from the RTT regression suite.

Flash and debug one image at a time. Break at the panic handler and let it
populate `g_panic` before inspecting the record. The assertion image should
record `NXT_PANIC_ASSERT`, the source file, line, failed expression and current
task. The HardFault image should record `NXT_PANIC_HARDFAULT`, the current task,
the PSP frame and fault status. Check that the stacked PC identifies the
deliberate undefined instruction and that the undefined-instruction status
bit is set. Verify that normal task execution does not resume. Reset the
board between cases.

## 4. Unit Tests

Unit tests validate individual kernel components.

Examples include:

* Mutex tests
* Scheduler tests
* Task tests
* Timer tests
* Event flag tests

A unit test should ideally isolate the behavior under test and minimize dependencies on unrelated components.

## 5. Integration Tests

Integration tests validate interactions between multiple kernel components.

Examples include:

```text
Task
  +
Mutex
  +
Scheduler
```

or:

```text
Task
  +
Stream Buffer
  +
Scheduler
```

Integration testing is particularly important for concurrency-related functionality.

## 6. Scheduler Testing

Scheduler tests should verify:

* Priority selection
* Ready-state transitions
* Blocking
* Unblocking
* Time slicing
* Scheduling policy behavior
* Context switching
* Task rotation
* Idle task behavior

Tests should also verify that lower-priority tasks receive execution when higher-priority tasks block or yield according to the configured scheduling policy.

## 7. Synchronization Testing

Synchronization tests should cover:

* Acquisition
* Release
* Ownership
* Blocking
* Timeout
* Recursive behavior where supported
* Invalid usage
* Multiple-task contention

## 8. Timer Testing

Timer tests should verify:

* Timer creation
* Timer start
* Timer expiration
* Timer restart
* Timer cancellation
* Timeout behavior
* Tick-related behavior

Timing tests should account for the configured kernel tick and target clock.

## 9. Security Testing

Security-related tests should validate the boundaries and assumptions of the kernel security model.

Examples include:

* Invalid API usage
* Invalid object access
* Privilege boundaries
* System-call validation
* Configuration-dependent security behavior
* Fault handling

Security tests should avoid relying solely on successful execution paths.

## 10. Trace-Based Validation

NxtCore trace infrastructure can be used to observe kernel behavior.

A useful validation workflow is:

```text
Test
 |
 v
Kernel Execution
 |
 v
Trace Events
 |
 v
Trace Transport
 |
 v
Host Analyzer
 |
 v
Expected vs Actual Behavior
```

Trace data can be used to investigate scheduling, timing, task state transitions, and other runtime behavior.

## 11. Regression Testing

Every significant kernel change should be evaluated against existing tests.

Changes to common kernel infrastructure such as:

* Scheduler
* Task management
* Lists
* Synchronization
* Context switching
* System calls

can affect multiple subsystems.

Regression testing is therefore particularly important for these components.

## 12. Test Configuration

Tests should be configurable through Kconfig where appropriate.

A test configuration should make it possible to enable only the required test components without unnecessarily increasing the production image.

## 13. Test Development Guidelines

A new test should:

1. Have a clear purpose.
2. Test one primary behavior.
3. Verify expected results explicitly.
4. Test relevant error conditions.
5. Avoid unnecessary timing assumptions.
6. Clean up resources.
7. Produce deterministic results where possible.
8. Be repeatable.

## 14. Test Failure Investigation

When a test fails:

```text
Test Failure
    |
    v
Reproduce
    |
    v
Determine failing component
    |
    v
Inspect trace/debug information
    |
    v
Identify root cause
    |
    v
Fix
    |
    v
Run regression tests
```

For scheduler and concurrency failures, trace data should be considered an important diagnostic source.

## 15. Definition of Done

A kernel feature should generally be considered complete only after:

* Implementation is complete.
* Public API is documented.
* Configuration is documented.
* Unit tests exist where appropriate.
* Integration behavior is verified.
* Regression tests pass.
* Documentation is generated successfully.
* Target behavior has been validated when hardware is required.
