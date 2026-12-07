# NxtCore-SRT architecture and correctness checklist

Review baseline: 2026-12-05. Formatting follow-up: 2026-12-06. Scope: correct and consolidate existing components;
no new scheduling policies, IPC features, or hardware protection features.
Preserve existing section comments and update inaccurate contracts.

Checked items require implementation and a recorded verification result.
Hardware validation is separate from build or host verification. The successful
24-hour system soak is baseline evidence for its externally synchronized workload,
not proof of component concurrency or lifecycle edge cases.

## Architecture decisions

- Retain scheduler/policy/port separation and caller-owned object storage.
- Keep existing syscall IDs stable; append missing services.
- Every supported public component operation must have an explicit API route,
  validation and feature-disabled behavior. Internal/ISR paths must not invoke SVC.
- Blocking operations must preserve deferred completion across SVC/PendSV.
- Do not silently invent blocking IPC support during this correctness pass.
- Logical privilege checks do not imply CONTROL/MPU isolation.

## Ordered implementation checklist

- [x] A01 Inventory existing public operations and map API, syscall and kernel routes.
- [x] B01 Initialize registry nodes; reject live object reinitialization and failed registration.
- [x] B02 Initialize timer timeout state and validate modes; preserve rearm/stop behavior.
- [x] B03 Serialize stream-buffer transfers, reset and snapshots.
- [x] B04 Derive minimum task stack from context, guard and alignment requirements.
- [x] B05 Validate timer query outputs and preserve outputs on errors.
- [x] B06 Correct CPU/idle accounting and snapshot consistency.
- [x] B07 Audit object constructors, reset identity/ownership and destruction semantics.
- [x] B08 Audit task deletion, return, suspension and storage reuse boundaries.
- [x] B09 Make unsupported blocking IPC timeouts explicit; preserve immediate operations.
- [x] A02 Complete existing public API and syscall routes with pointer/object/context checks.
- [x] A03 Audit syscall table metadata, feature gates, permissions and wrapper declarations.
- [x] D01 Reconcile public and internal comments with implemented behavior.
- [x] T01 Add meaningful host regressions and fail CI when no tests are registered.
- [x] T02 Complete the final build matrix after the formatting follow-up.
- [x] T03 Record hardware regression cases required after these changes.

## Existing limitations to retain explicitly

- [x] L01 Mutex priority inheritance is absent: configuration must not promise it.
- [x] L02 Timer callbacks run in masked tick context: keep bounded/nonblocking contract.
- [ ] L03 PRIMASK sections include copies and scans: measure supported worst-case bounds.
- [x] L04 EDF/RMS remain unsupported and must not be advertised as release features.
- [ ] L05 Archive source/configuration/compiler/analyzer identity with future hardware runs.

## Architecture review outcome

The scheduler/policy/port split and caller-owned storage remain intact. Public
component entry points now reside in `api/nxt_api.c` and route through validated
syscalls. Private component backends are declared in their existing component headers;
Each syscall-table entry selects a dedicated `nxt_kernel_*` handler in
`kernel/core/nxt_kernel.c`. Shared helpers check ranges, identity, registration,
ownership, and feature availability before invoking them. Core scheduler,
registry, stack, platform, trace and channel helpers retain their internal or
module-specific interfaces.

No new scheduling policy, blocking IPC implementation, priority-inheritance
algorithm or hardware protection model was introduced. The existing CPU snapshot
is exposed by `nxt_get_cpu_stats`; the diagnostic API now uses its syscall route.
Existing syscall numbers and the request layout are preserved; missing service
IDs and component capability bits were appended.

## Completed corrections and evidence

| Items | Correction | Evidence |
| --- | --- | --- | --- |
| B01, B07 | Detached registry-node initialization, duplicate/live-create rejection, serialized registry operations and membership-aware removal. | `correctness.object`, target builds. |
| B02 | Complete timer timeout initialization, valid modes, periodic reload and callback-side stop. | `correctness.timer`. |
| B03 | Serialized stream transfers/reset and snapshots captured before unlock. | `correctness.stream`; real interrupt interleavings remain a hardware check. |
| B04 | Cortex-M context constants include EXC_RETURN; task minimum includes guard and alignment allowance. | Port/task source review and target builds; hardware boundary checks pending. |
| B05 | NULL timer query outputs rejected; failed queries preserve outputs. | Wrapper review and target compilation; hardware API rejection checks pending. |
| B06 | One current-task accounting baseline, tick samples, coherent snapshots and no idle double counting. | `correctness.cpu`, including simulated DWT wrap. |
| B07 | Pool reset preserves identity, ownership and sharing; live allocations prevent reset/destruction. | `correctness.pool`. |
| B08 | Ownership grants revoked before TCB reuse; blocked/idle/mutex-owner deletion rejected; delete trace emitted once. | Ownership regression, scheduler review; actual PendSV lifecycle checks pending. |
| B09 | Unsupported IPC waits rejected explicitly rather than ignored. | Stream and dispatch regressions. |
| A02, A03 | 47 existing component routes plus CPU snapshot, initialized requests, deferred semaphore completion and explicit disabled-service behavior. | `correctness.dispatch`, `correctness.semaphore`, full and disabled-component target builds. |
| D01 | Full file banners, existing section layout, readable signatures/initializers, component grouping and accurate contracts. | Formatting review, C-token comparison for whitespace/comment transformations and builds. |
| T01 | Eight registered host regression suites; CI fails on empty discovery. | Host CTest; assertions remain active in Release. |

The sync regression also covers recursive mutex ownership transfer, live mutex
recreation rejection, event polling, invalid options, auto-clear and deletion
while waiting. Existing mutex recursion/timeout configuration switches are
honored. Unimplemented priority inheritance and BASEPRI selection remain disabled.

## Compatibility notes

- Public component calls now require Thread mode with interrupts enabled; they
  do not nest SVC from ISR/timer callback/critical-section context.
- Semaphore public initialization registers its object. Remove a separate
  registration call; bootstrap objects still need an explicit sharing grant.
- Queue/mailbox/stream/pool waits must use `NXT_NO_WAIT`; unsupported waits
  return an error status and leave output arguments unchanged.
- Mailbox and stream objects retain their existing static-lifetime API; no new
  public destruction feature was added.
- Public queue/mailbox statistics queries copy coherent snapshots into caller
  storage; private backend views do not cross the public API.
- The current public API requires validated SVC dispatch. Unsupported builds
  with syscall routing/validation disabled now fail clearly at configuration.

## Remaining verification checklist

- [ ] H01 Rerun scheduler, task, mutex, event, semaphore, queue, mailbox, stream
  and timer firmware tests through the new public syscall routes.
- [ ] H02 Exercise task return/self-delete/external-delete and immediate storage
  reuse on real PendSV; cover ownership revocation and blocked-state rejection.
- [ ] H03 Exercise timeout-versus-give/unlock/set races and callback-side timer
  stop/restart/delete with simultaneous expirations.
- [ ] H04 Check minimum stack/guard behavior and interrupt/critical-context API
  rejection on target hardware.
- [ ] H05 Repeat the integrated soak with the corrected firmware. The archived
  baseline PASS is not validation of this changed kernel.
- [ ] H06 Measure worst-case PRIMASK duration, tick cost and dispatch latency
  under supported maximum object counts, copies and timeout bursts.
- [ ] H07 Capture actual scheduler configuration in test provenance. The baseline
  SoakReal config selects priority round robin while system_soak.yml declares
  fixed priority; distinct task priorities do not distinguish these policies.
- [ ] H08 Archive compiler/configuration/source/analyzer identity with the next run.

## Verification log

- Baseline host CMake builds only a common library; CTest reports no tests.
- Baseline SoakReal targets build; existing captured soak has 1,449 consecutive
  successful pipeline cycles and no target-reported trace drops.

- 2026-12-06: formatting pass follows existing banners, Doxygen, section grouping,
  multiline declarations and designated syscall-table initializers. Host Debug
  and Release regression results and the final target build matrix are recorded
  below. No hardware was flashed during this pass.

### Final validation, 2026-12-06

- Host Debug: **8/8 passed** (`correctness.object`, `timer`, `stream`,
  `semaphore`, `pool`, `cpu`, `dispatch`, `sync`).
- Host Release: **8/8 passed**, with regression assertions active.
- GNU Arm 14.3.1 release matrix: **22 firmware targets built and linked**.
  Build log: `Test-Proj/build/ArchitectureRelease/build.log`.
- Debug soak targets: **test_system_soak and test_system_soak_idle built**.
  Build log: `Test-Proj/build/SoakReal/architecture-review-build.log`.
- Optional components disabled: **test_scheduler_idle built and linked**.
  Build log: `Test-Proj/build/ArchitectureDisabled/build.log`.
- Build logs inspected: no compiler warnings/errors in the final matrix.
- `git diff --check`: passed. Formatting/comment transformations were checked
  for unchanged C tokens; declaration grouping and designated initializers were
  also verified by compilation and the syscall-table regression.
- The installed GNU Arm 10 toolchain cannot link this project's READONLY linker
  sections; validation used the existing supported GNU Arm 14.3.1 installation.
- No hardware was flashed and no new soak result is claimed for this revision.

## Existing component route inventory

Public functions below are implemented in `api/nxt_api.c`. Their matching
IDs select individual handlers in `kernel/core/nxt_kernel.c`, which call
private backends without a second service-ID switch. Binary
semaphore initialization delegates to the semaphore-init route. Kernel helpers
(registry traversal, scheduler internals, port and trace transport) remain internal.

| Public service | Syscall ID | Kernel handler |
| --- | --- | --- |
| `nxt_semaphore_create` | `NXT_SYSCALL_SEMAPHORE_CREATE` | `nxt_kernel_semaphore_create` |
| `nxt_semaphore_take` | `NXT_SYSCALL_SEMAPHORE_TAKE` | `nxt_kernel_semaphore_take` |
| `nxt_semaphore_give` | `NXT_SYSCALL_SEMAPHORE_GIVE` | `nxt_kernel_semaphore_give` |
| `nxt_semaphore_get_count` | `NXT_SYSCALL_SEMAPHORE_GET_COUNT` | `nxt_kernel_semaphore_get_count` |
| `nxt_semaphore_get_max_count` | `NXT_SYSCALL_SEMAPHORE_GET_MAX_COUNT` | `nxt_kernel_semaphore_get_max_count` |
| `nxt_semaphore_reset` | `NXT_SYSCALL_SEMAPHORE_RESET` | `nxt_kernel_semaphore_reset` |
| `nxt_semaphore_destroy` | `NXT_SYSCALL_SEMAPHORE_DESTROY` | `nxt_kernel_semaphore_destroy` |
| `nxt_semaphore_get_waiter_count` | `NXT_SYSCALL_SEMAPHORE_GET_WAITER_COUNT` | `nxt_kernel_semaphore_get_waiter_count` |
| `nxt_queue_create` | `NXT_SYSCALL_QUEUE_CREATE` | `nxt_kernel_queue_create` |
| `nxt_queue_destroy` | `NXT_SYSCALL_QUEUE_DESTROY` | `nxt_kernel_queue_destroy` |
| `nxt_queue_send` | `NXT_SYSCALL_QUEUE_SEND` | `nxt_kernel_queue_send` |
| `nxt_queue_receive` | `NXT_SYSCALL_QUEUE_RECEIVE` | `nxt_kernel_queue_receive` |
| `nxt_queue_peek` | `NXT_SYSCALL_QUEUE_PEEK` | `nxt_kernel_queue_peek` |
| `nxt_queue_reset` | `NXT_SYSCALL_QUEUE_RESET` | `nxt_kernel_queue_reset` |
| `nxt_queue_get_count` | `NXT_SYSCALL_QUEUE_GET_COUNT` | `nxt_kernel_queue_get_count` |
| `nxt_queue_get_free` | `NXT_SYSCALL_QUEUE_GET_FREE` | `nxt_kernel_queue_get_free` |
| `nxt_queue_is_empty` | `NXT_SYSCALL_QUEUE_IS_EMPTY` | `nxt_kernel_queue_is_empty` |
| `nxt_queue_is_full` | `NXT_SYSCALL_QUEUE_IS_FULL` | `nxt_kernel_queue_is_full` |
| `nxt_queue_get_stats` | `NXT_SYSCALL_QUEUE_GET_STATS` | `nxt_kernel_queue_get_stats` |
| `nxt_mailbox_create` | `NXT_SYSCALL_MAILBOX_CREATE` | `nxt_kernel_mailbox_create` |
| `nxt_mailbox_send` | `NXT_SYSCALL_MAILBOX_SEND` | `nxt_kernel_mailbox_send` |
| `nxt_mailbox_receive` | `NXT_SYSCALL_MAILBOX_RECEIVE` | `nxt_kernel_mailbox_receive` |
| `nxt_mailbox_peek` | `NXT_SYSCALL_MAILBOX_PEEK` | `nxt_kernel_mailbox_peek` |
| `nxt_mailbox_clear` | `NXT_SYSCALL_MAILBOX_CLEAR` | `nxt_kernel_mailbox_clear` |
| `nxt_mailbox_get_state` | `NXT_SYSCALL_MAILBOX_GET_STATE` | `nxt_kernel_mailbox_get_state` |
| `nxt_mailbox_get_stats` | `NXT_SYSCALL_MAILBOX_GET_STATS` | `nxt_kernel_mailbox_get_stats` |
| `nxt_stream_buffer_create` | `NXT_SYSCALL_STREAM_BUFFER_CREATE` | `nxt_kernel_stream_buffer_create` |
| `nxt_stream_buffer_reset` | `NXT_SYSCALL_STREAM_BUFFER_RESET` | `nxt_kernel_stream_buffer_reset` |
| `nxt_stream_buffer_send` | `NXT_SYSCALL_STREAM_BUFFER_SEND` | `nxt_kernel_stream_buffer_send` |
| `nxt_stream_buffer_receive` | `NXT_SYSCALL_STREAM_BUFFER_RECEIVE` | `nxt_kernel_stream_buffer_receive` |
| `nxt_stream_buffer_bytes_available` | `NXT_SYSCALL_STREAM_BUFFER_BYTES_AVAILABLE` | `nxt_kernel_stream_buffer_bytes_available` |
| `nxt_stream_buffer_space_available` | `NXT_SYSCALL_STREAM_BUFFER_SPACE_AVAILABLE` | `nxt_kernel_stream_buffer_space_available` |
| `nxt_stream_buffer_capacity` | `NXT_SYSCALL_STREAM_BUFFER_CAPACITY` | `nxt_kernel_stream_buffer_capacity` |
| `nxt_stream_buffer_is_empty` | `NXT_SYSCALL_STREAM_BUFFER_IS_EMPTY` | `nxt_kernel_stream_buffer_is_empty` |
| `nxt_stream_buffer_is_full` | `NXT_SYSCALL_STREAM_BUFFER_IS_FULL` | `nxt_kernel_stream_buffer_is_full` |
| `nxt_mempool_create` | `NXT_SYSCALL_MEMPOOL_CREATE` | `nxt_kernel_mempool_create` |
| `nxt_mempool_destroy` | `NXT_SYSCALL_MEMPOOL_DESTROY` | `nxt_kernel_mempool_destroy` |
| `nxt_mempool_alloc` | `NXT_SYSCALL_MEMPOOL_ALLOC` | `nxt_kernel_mempool_alloc` |
| `nxt_mempool_free` | `NXT_SYSCALL_MEMPOOL_FREE` | `nxt_kernel_mempool_free` |
| `nxt_mempool_reset` | `NXT_SYSCALL_MEMPOOL_RESET` | `nxt_kernel_mempool_reset` |
| `nxt_mempool_get_stats` | `NXT_SYSCALL_MEMPOOL_GET_STATS` | `nxt_kernel_mempool_get_stats` |
| `nxt_mempool_get_block_size` | `NXT_SYSCALL_MEMPOOL_GET_BLOCK_SIZE` | `nxt_kernel_mempool_get_block_size` |
| `nxt_mempool_get_block_count` | `NXT_SYSCALL_MEMPOOL_GET_BLOCK_COUNT` | `nxt_kernel_mempool_get_block_count` |
| `nxt_mempool_get_free_blocks` | `NXT_SYSCALL_MEMPOOL_GET_FREE_BLOCKS` | `nxt_kernel_mempool_get_free_blocks` |
| `nxt_mempool_get_used_blocks` | `NXT_SYSCALL_MEMPOOL_GET_USED_BLOCKS` | `nxt_kernel_mempool_get_used_blocks` |
| `nxt_mempool_is_empty` | `NXT_SYSCALL_MEMPOOL_IS_EMPTY` | `nxt_kernel_mempool_is_empty` |
| `nxt_mempool_is_full` | `NXT_SYSCALL_MEMPOOL_IS_FULL` | `nxt_kernel_mempool_is_full` |

| `nxt_get_cpu_stats` | `NXT_SYSCALL_CPU_STATS_GET` | `nxt_kernel_cpu_stats_get` |

## Dedicated handler design correction, 2026-12-06

- [x] A04 Replace the shared component handler and second ID switch with one
  named kernel handler per syscall-table entry; retain common validation helpers.
- [x] A05 Update regressions to invoke the handler selected by the real table,
  check selected handler identities and reject NULL direct-handler requests.
- [x] T04 Validate Debug/Release host tests and enabled/disabled target builds
  after the dedicated-handler refactor.

The service IDs, permissions, request ABI, public APIs and component behavior
are unchanged. The dispatch source remains grouped by component, with individual
Doxygen-documented handlers matching the existing task/mutex/timer/event pattern.

Dedicated-handler validation: host Debug **8/8 passed**, host Release **8/8
passed**, all **22 release firmware targets built**, and the optional-component-
disabled idle target linked. The table regression now invokes actual table-selected
handlers and verifies selected handler identities. `git diff --check` passed.
No hardware was flashed; existing hardware verification items remain open.

The latest release build also reports unused-variable warnings in the demo
application and enum-comparison warnings in firmware tests. These warnings are
separate from the dedicated-handler change; successful linking is not a claim
that the complete application/test tree is warning-free.

## Consolidation into existing files, 2026-12-06

- [x] A06 Remove the separate component dispatch source and private header.
- [x] A07 Place all dedicated service handlers and shared validation helpers
  in `kernel/core/nxt_kernel.c`, with handler declarations in `nxt_kernel.h`.
- [x] A08 Place each backend declaration in its own existing component header;
  retain one named handler per syscall-table entry.
- [x] A09 Compile the real consolidated kernel in host tests, using simulated
  processor/scheduler hooks rather than substitute syscall handlers. Kernel
  critical sections now use the existing port masking helpers, preserving
  nesting and prior interrupt state; regressions cover both cases.
- [x] T05 Rerun host Debug/Release and enabled/disabled target builds after consolidation.

The obsolete component files and their CMake/include references are removed.
The public API, service IDs, permissions and individual table routes are retained.

Consolidation validation: host Debug **8/8 passed**, host Release **8/8 passed**,
**22 release firmware targets built**, and the optional-component-disabled idle
firmware linked. Host dispatch regressions now compile the real `nxt_kernel.c`.
Source/include/CMake searches found no references to the removed component files;
`git diff --check` passed. Hardware validation remains pending.

## Canonical public component API, 2026-12-06

- [x] A10 Declare all 48 semaphore (including binary initialization), queue,
  mailbox, stream-buffer and memory-pool services explicitly in nxt_api.h,
  grouped and documented in the existing API style.
- [x] A11 Verify each declaration has exactly one implementation in nxt_api.c.
  Component headers retain control-block types and private backend declarations;
  applications include nxt_api.h for public calls.
- [x] T06 Validate host tests and firmware builds after the declaration move.

This corrects declaration ownership rather than adding duplicate public prototypes
or new services. Public names, signatures, syscall routes and behavior are retained.

Public-header validation: all 48 moved service declarations have exactly one
matching implementation in nxt_api.c. Host Debug and Release tests pass **8/8**;
all **22 release firmware targets** and the optional-component-disabled idle target
build successfully. `git diff --check` passes. Applications should include
`nxt_api.h` for public component calls; type/backend-only headers no longer serve
as implicit public API declaration owners.

## Uniform status and lifecycle API, 2026-12-06

- [x] A12 All 76 public declarations and definitions use nxt_api_status_t.
- [x] A13 Counts, states, predicates and stream transfer lengths use required
  output pointers; failed calls preserve the previous output value.
- [x] A14 Queue/mailbox statistics queries copy validated snapshots under kernel
  serialization instead of returning pointers into control blocks.
- [x] A15 Object lifecycle names use create/destroy consistently. OS startup
  remains nxt_os_init/nxt_os_start and now returns status for invalid phases.
- [x] A16 Migrate application/firmware callers and bump syscall service ABI to 2.
  Existing service numeric IDs and permission bit values retain their positions.
- [x] T07 Add a public-wrapper regression using the real API, syscall wrappers,
  kernel handlers and table over a simulated SVC transport. Covers output NULLs,
  partial transfers, unsupported waits, masked-context rejection and snapshots.
- [x] T08 Validate the final host and target matrix for the uniform public API.

### Source migration

| Previous public call | Current public call |
| --- | --- |
| `nxt_task_delete`, `nxt_timer_delete`, `nxt_event_flags_delete` | Corresponding `_destroy` call |
| `nxt_semaphore_init`, `nxt_binary_semaphore_init`, `nxt_stream_buffer_init` | Corresponding `_create` call |
| `count = nxt_queue_get_count(queue)` | `status = nxt_queue_get_count(queue, &count)` |
| `empty = nxt_queue_is_empty(queue)` | `status = nxt_queue_is_empty(queue, &empty)` |
| `bytes = nxt_stream_buffer_send(stream, data, size, timeout)` | `status = nxt_stream_buffer_send(stream, data, size, timeout, &bytes)` |
| `stats_ptr = nxt_queue_get_stats(queue)` | `status = nxt_queue_get_stats(queue, &stats_snapshot)` |

All public functions report status. Successful OS start transfers to scheduling
and does not return; invalid startup/init phases return INVALID_CONTEXT. A
successful stream transfer may report zero or a partial byte count via its output.
This is a source/service-ABI change: recompile every caller with the current
headers. Mailbox, stream and mutex retain their existing supported lifetime
operations; no previously unimplemented destroy feature was added.

Uniform-API verification: **76/76 declarations and definitions match**, every
public return type is explicitly nxt_api_status_t, and no public object lifecycle
uses init/delete names. OS init/start are intentional startup controls. Host
Debug and Release suites pass **9/9**, including real public wrappers over the
simulated SVC transport. **22 release firmware targets**, both Debug soak targets
and the optional-component-disabled idle target build successfully. Existing
firmware/demo warning cleanup remains separate. No hardware run is claimed for
this source/service-ABI change; rebuild all clients against ABI version 2.

## Dedicated typed syscall wrappers, 2026-12-07

- [x] A17 Remove the generic component syscall function and its public declaration.
- [x] A18 Give each component API a matching typed nxt_syscall_* wrapper. The
  binary-semaphore wrapper specializes the counting-create wrapper without a
  new service ID; CPU queries also have a dedicated typed wrapper.
- [x] A19 Keep nxt_api.c responsible for forwarding typed calls. Syscall wrappers
  own request initialization, argument packing, SVC entry and output extraction.
  Timer creation follows this rule too; nxt_syscall_invoke remains private/shared.
- [x] A20 Preserve IDs, ABI version 2, permissions, request words, context rejection
  and successful/deferred result propagation. Errors do not publish scalar outputs.
- [x] T09 Verify typed wrapper declarations/definitions, real public-wrapper host
  regressions and enabled/disabled firmware builds after removing generic transport.

Typed-wrapper verification: Debug and Release host suites pass **9/9** each,
including public semaphore/pool wrappers, output preservation and null-output
checks. Public API declarations/definitions and typed syscall declarations/
definitions match. All **22 Release firmware targets**, both Debug soak targets
and the optional-component-disabled idle target build successfully. No generic
component transport remains in the API/syscall sources. Hardware execution and
a new soak run remain pending; the existing 24-hour trace predates this change.
